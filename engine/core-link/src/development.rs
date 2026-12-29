use crate::links::{loader_paint, BOUND_ROWS, IMAGE_ROWS};
use crate::{dynamic, dynamic_images, style, APPKIT_LITERAL_COLOURS, DYNAMIC_LITERAL_COLOURS};
use exact_core_plan::{
    tabs, Declaration, Links, SourceLinks, StyleColumn, StyleUnit, DYNAMIC_SOURCES, FULL_THEME,
    IMAGES, IMAGE_ERRORS, TABS,
};
use exact_plan::{BindingsRow, Plan, Value};

pub const DATA: SourceLinks = DYNAMIC_SOURCES
    .with_viewport()
    .with_geometry()
    .with_host_facts()
    .with_page();

pub(super) fn source_readers(
    selectors: &mut String,
    plan: &Plan,
    admission: &exact_core_plan::Admission,
) {
    if !plan.visit_inputs.is_empty() {
        selectors.push_str(".with_visit_inputs()");
    }
    if !plan.resource_pages.is_empty() {
        selectors.push_str(".with_pages()");
    }
    if plan
        .mutations
        .iter()
        .any(|m| plan.slot(m.slot).owner.is_some())
    {
        selectors.push_str(".with_mutation_owners()");
    }
    if !plan.mutation_failures.is_empty() {
        selectors.push_str(".with_failures()");
    }
    if plan.reads_split() {
        selectors.push_str(".with_split_reads()");
    } else if admission.used.contains_key("resource.exactViewport") {
        selectors.push_str(".with_viewport()");
    }
    if admission.used.contains_key("resource.exactGeometry")
        || admission.used.contains_key("resource.exactNativeChain")
    {
        selectors.push_str(".with_geometry()");
    }
}

pub(super) const fn dynamic_theme(
    mut theme: exact_core_plan::ThemeLink,
) -> exact_core_plan::ThemeLink {
    theme.batch = Some(crate::style::theme_batch::run);
    theme
}

/// Dynamic windows on Apple, Linux and Windows present split routes.
pub const fn dynamic_window(column: StyleColumn, images: bool) -> Links {
    let links = if images {
        dynamic_images(column)
    } else {
        dynamic(column)
    };
    split_readers(links, false)
}

const fn apple_column(mac: bool) -> StyleColumn {
    if mac {
        StyleColumn::Web
    } else {
        StyleColumn::Ios
    }
}

/// Computed choices bypass the fixed metric lookup. Ask the same release table
/// before trying the general reader for values the author wrote.
pub const fn apple_development(mac: bool, images: bool) -> Links {
    const fn release(mac: bool) -> &'static StyleUnit {
        if mac {
            APPKIT_LITERAL_COLOURS.styles.unwrap()
        } else {
            DYNAMIC_LITERAL_COLOURS.styles.unwrap()
        }
    }
    fn parse<const MAC: bool>(p: &Plan, b: &BindingsRow, v: &Value) -> Option<Declaration> {
        let styles = release(MAC);
        let column = apple_column(MAC);
        (styles.parse)(p, b, v)
            .or_else(|| styles.metric?(p, b, v, column))
            .or_else(|| {
                if b.written {
                    style::parse_in_column(p, b, v, column)
                } else {
                    None
                }
            })
    }
    const fn read<const MAC: bool, const ROWS: u32>(base: Links) -> StyleUnit {
        StyleUnit {
            metric: release(MAC).metric,
            parse: parse::<MAC>,
            paint: Some(
                &const {
                    loader_paint::<ROWS, true>().with_accent_roles(if MAC {
                        style::appkit_pair
                    } else {
                        style::accent_pair
                    })
                },
            ),
            ..*base.styles.unwrap()
        }
    }
    const PLAIN: Links = dynamic(StyleColumn::Web);
    const PICTURES: Links = dynamic_images(StyleColumn::Web);
    let (base, styles) = match (mac, images) {
        (true, false) => (PLAIN, &const { read::<true, BOUND_ROWS>(PLAIN) }),
        (true, true) => (PICTURES, &const { read::<true, IMAGE_ROWS>(PICTURES) }),
        (false, false) => (PLAIN, &const { read::<false, BOUND_ROWS>(PLAIN) }),
        (false, true) => (PICTURES, &const { read::<false, IMAGE_ROWS>(PICTURES) }),
    };
    Links {
        native: Some(if mac {
            &super::NativeTables::APPKIT_WINDOW
        } else {
            &super::NativeTables::UIKIT_WINDOW
        }),
        styles: Some(styles),
        ..base.in_column(apple_column(mac))
    }
}

/// A shared Apple development host must be able to open a split route in the next plan.
pub const fn apple_window(mac: bool, images: bool) -> Links {
    split_readers(apple_development(mac, images), false)
}

/// A window can load a different plan on the next launch. Only per-app
/// products select the reader from the current plan.
pub const fn split_readers(mut links: Links, accounts: bool) -> Links {
    links.data = Some(if accounts {
        &const { DATA.with_accounts().with_split_reads() }
    } else {
        &const { DATA.with_split_reads() }
    });
    links
}

/// Use the same links for preview admission and session startup (LLP 1258.003).
pub fn development(plan: &Plan, column: StyleColumn, accounts: bool) -> Links {
    let base = split_readers(dynamic(column), accounts);
    Links {
        theme: Some(dynamic_theme(FULL_THEME)),
        property_mask: (base.property_mask & !TABS) | tabs(plan) | IMAGES | IMAGE_ERRORS,
        ..base
    }
}

#[cfg(test)]
#[path = "development_tests.rs"]
mod tests;
