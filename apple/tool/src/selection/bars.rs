//! What headers, navigation bars and tabs need.
use super::*;

pub(crate) fn leading_titles(plan: &Plan) -> bool {
    let aligned = |node: &NodesRow| {
        node_styles(plan, node).any(|b| {
            b.written
                && b.is_style(StyleId::TextAlign)
                && (may_return_word(plan, &b, "start") || may_return_word(plan, &b, "left"))
        })
    };
    bar_titles(plan, aligned, |level| level != 1.0)
}

pub(crate) fn large_titles(plan: &Plan) -> bool {
    let leveled = |node: &NodesRow| has_prop(plan, node, PropId::AccessibilityHeadingLevel);
    bar_titles(plan, leveled, |level| level == 1.0)
}

fn bar_titles(plan: &Plan, style: impl Fn(&NodesRow) -> bool, size: fn(f64) -> bool) -> bool {
    if plan.router.is_none() {
        return false;
    }
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let titles = plan.nodes.iter().filter(|node| {
        node.node_type == NodeType::Text as u8
            && style(node)
            && node_props(plan, node).any(|b| {
                b.is_prop(PropId::AccessibilityRole) && may_return_word(plan, &b, "heading")
            })
            && exact_apple_stamp::popovers::last_prop(plan, node, PropId::AccessibilityHeadingLevel)
                .and_then(|b| exact_core_plan::literal_numbers(plan, &b))
                .is_none_or(|levels| levels.iter().any(|&level| size(level)))
    });
    let bars = headers::bars(plan, &mounts);
    !bars.is_empty()
        && titles
            .flat_map(|node| mounts.ancestors(&node))
            .any(|id| bars.contains(&id))
}

pub(crate) fn prominent_header_button(plan: &Plan) -> bool {
    use exact_apple_stamp::popovers::last_prop;

    let styled = plan.nodes.iter().filter(|node| {
        last_prop(plan, node, PropId::ButtonStyle)
            .is_some_and(|style| may_return_word(plan, &style, "bordered-prominent"))
    });
    in_header(plan, styled, false)
}

pub(super) fn bar_disabled(plan: &Plan, route: &NodesRow) -> bool {
    node_props(plan, route)
        .any(|b| b.is_prop(PropId::NavigationBar) && literal_string(plan, b.expr) == Some("none"))
}

pub(super) fn projects_bar(plan: &Plan, header: &NodesRow) -> bool {
    !appearance_none(plan, header)
        && !header
            .parent
            .is_some_and(|route| bar_disabled(plan, &plan.node(route)))
}

pub(super) fn is_header(plan: &Plan, node: &NodesRow) -> bool {
    node_props(plan, node)
        .any(|b| b.is_prop(PropId::SemanticTag) && literal_string(plan, b.expr) == Some("header"))
}

fn in_header(plan: &Plan, mut nodes: impl Iterator<Item = NodesRow>, bar: bool) -> bool {
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    nodes.any(|node| {
        mounts.ancestors(&node).into_iter().any(|parent| {
            let header = plan.node(parent);
            is_header(plan, &header) && (!bar || projects_bar(plan, &header))
        })
    })
}

pub fn search_controls(plan: &Plan) -> bool {
    property_values(plan, PropId::ToolbarPlacement)
        .any(|code| literal_string(plan, code) == Some("search"))
}

pub(super) fn search_fields(plan: &Plan) -> impl Iterator<Item = NodesRow> + '_ {
    fields::inputs(plan).filter(|node| {
        node_props(plan, node).any(|b| {
            b.id == PropId::Type as u16
                && literal_string(plan, b.expr).is_none_or(|value| value == "search")
        })
    })
}

pub fn header_search(plan: &Plan) -> bool {
    plan.router.is_some() && in_header(plan, search_fields(plan), false)
}

/// Whether a page can give its search field to UIKit, from its header or its bottom toolbar.
pub fn uikit_search(plan: &Plan) -> bool {
    header_search(plan) || plan.router.is_some() && toolbar_search(plan)
}

/// Whether a row asks for the page's bottom toolbar, which the engine's `publish_toolbar` fills.
pub(super) fn bottom_toolbar(plan: &Plan, row: &NodesRow) -> bool {
    use exact_apple_stamp::popovers::last_prop;
    !appearance_none(plan, row)
        && last_prop(plan, row, PropId::AccessibilityRole)
            .is_some_and(|b| names_role(plan, b.expr, &["toolbar"]))
        && last_prop(plan, row, PropId::ToolbarPlacement)
            .is_some_and(|b| may_return_word(plan, &b, "bottom"))
}

/// Whether a search field can be a direct child of a bottom toolbar.
fn toolbar_search(plan: &Plan) -> bool {
    let mut cache = ComponentCache::default();
    let mounts: Mounts = Mounts::new(plan, &mut cache);
    search_fields(plan).any(|field| {
        let parents = mounts.ancestors_until(field.parent, field.arm, None, |_, _, _| true);
        parents
            .into_iter()
            .any(|id| bottom_toolbar(plan, &plan.node(id)))
    })
}

/// Whether a page's bar may have a subtitle, by the rule of `exact_schema::bars::header_shape`:
/// a text outside the bar's items, in a header with a heading. A text counts when the plan cannot
/// decide, because a missed subtitle would be visible nowhere.
pub fn header_subtitle(plan: &Plan) -> bool {
    use exact_apple_stamp::popovers::last_prop;
    use PropId::{AccessibilityRole as Role, Commandfor, Href, Popover, Popovertarget};
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let text = |node: &NodesRow| node.node_type == NodeType::Text as u8;
    let titled: std::collections::BTreeSet<_> = (plan.nodes.iter())
        .filter(|node| {
            let role = last_prop(plan, node, Role).filter(|_| text(node));
            role.is_some_and(|b| names_role(plan, b.expr, &["heading"]))
        })
        .flat_map(|node| mounts.ancestors(&node))
        .collect();
    let word = |node: &NodesRow, prop| {
        let written = last_prop(plan, node, prop).and_then(|b| literal_string(plan, b.expr));
        written.filter(|word| !word.trim().is_empty())
    };
    let item = |node: &NodesRow| {
        let mut events = node.handlers.iter().map(|id| plan.handler(id).event);
        let words = [Href, Commandfor, Popovertarget, Popover];
        events.any(|event| event == EventKind::Press)
            || words.iter().any(|&prop| word(node, prop).is_some())
            || matches!(word(node, Role), Some("link" | "status" | "tablist"))
    };
    let above = |node: &NodesRow| enclosing_row(plan, node);
    let shown = plan.nodes.iter().filter(|node| {
        // The bar reads a text beside the heading in a pressable title.
        let mut boxes = std::iter::successors(above(node), |&id| above(&plan.node(id)))
            .take_while(|&id| !is_header(plan, &plan.node(id)));
        text(node)
            && word(node, Role).is_none()
            && !item(node)
            && boxes.all(|id| titled.contains(&id) || !item(&plan.node(id)))
    });
    let bar = |id| titled.contains(&id) && is_header(plan, &plan.node(id));
    plan.router.is_some()
        && shown
            .flat_map(|node| mounts.ancestors(&node))
            .any(|id| bar(id) && projects_bar(plan, &plan.node(id)))
}

pub fn header_shortcuts(plan: &Plan) -> bool {
    let bound = |node: &NodesRow| has_prop(plan, node, PropId::AccessibilityKeyShortcuts);
    plan.router.is_some() && in_header(plan, plan.nodes.iter().filter(bound), true)
}

pub(crate) fn uikit_navigation_chrome(plan: &Plan) -> bool {
    navigation_chrome(plan) || leading_titles(plan)
}

pub fn navigation_chrome(plan: &Plan) -> bool {
    use PropId::{NavigationBar, NavigationScroll, ViewportFit};
    plan.router.is_some()
        && (native_property(plan, &[NavigationBar, NavigationScroll, ViewportFit])
            || exact_core_plan::native_tables::listeners(plan, EventKind::Navigate)
                .any(|(_, node)| node.node_type != NodeType::WebView as u8)
            || back_title(plan)
            || replacement_back(plan)
            || header_default(plan))
}

pub(crate) fn back_title(plan: &Plan) -> bool {
    plan.bindings
        .iter()
        .any(|b| b.is_prop(PropId::NavigationBackDisplay) && may_return_word(plan, &b, "text"))
}

fn replacement_back(plan: &Plan) -> bool {
    use PropId::{AccessibilityLabel, Disabled, Id, NavigationBack, TestId};
    let replaces = |node: &NodesRow| {
        let prop = |key| crate::admit::last_prop(plan, node, key);
        prop(AccessibilityLabel)
            .is_some_and(|b| literal_string(plan, b.expr).is_none_or(|s| !s.trim().is_empty()))
            || prop(TestId).is_some_and(|b| literal_string(plan, b.expr) != Some(""))
            || prop(Disabled).is_some_and(|b| {
                exact_core_plan::literal_value(plan, &b) != Some(exact_plan::Value::Bool(false))
            })
    };
    property_values(plan, NavigationBack).any(|code| {
        let name = literal_string(plan, code);
        return_if!(name == Some("") => false);
        plan.nodes.iter().any(|node| {
            let Some(id) = crate::admit::last_prop(plan, &node, Id) else {
                return false;
            };
            name.is_none_or(|s| may_return_word(plan, &id, s)) && replaces(&node)
        })
    })
}

/// Whether an app can start without a navigation bar and show one later. The page for an unknown
/// address does not count, so that an app without bars prepares none.
pub(crate) fn late_bar(plan: &Plan) -> bool {
    use PropId::{NavigationBack, NavigationKey};
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let headed = headers::always(plan, &mounts);
    // Contract gives each navigation root a `navigationBack`, empty when the author wrote none.
    let pages: Vec<_> = (plan.nodes.iter().enumerate())
        .map(|(i, page)| (NodesId(i as u32), page))
        .filter(|(id, page)| {
            has_prop(plan, page, NavigationKey)
                && !has_prop(plan, page, NavigationBack)
                && !headers::added_page(plan, *id)
        })
        .collect();
    // The first page of a stack has a bar only for its header.
    pages.iter().any(|(_, page)| !bar_disabled(plan, page))
        && (pages.iter()).any(|(id, page)| !headed.contains(id) || page_look(plan, page, "none"))
}

/// Whether a page can hide its navigation bar.
pub fn hidden_bars(plan: &Plan) -> bool {
    bar_look(plan, "none")
}

/// Whether a bar can keep no background over a scrolled page.
pub(crate) fn clear_bars(plan: &Plan) -> bool {
    bar_look(plan, "clear")
}

fn bar_look(plan: &Plan, word: &str) -> bool {
    plan.nodes.iter().any(|node| page_look(plan, &node, word))
}

fn page_look(plan: &Plan, page: &NodesRow, word: &str) -> bool {
    node_props(plan, page)
        .any(|b| b.is_prop(PropId::NavigationBar) && may_return_word(plan, &b, word))
}

/// Whether the element can be a tab.
fn is_tab(plan: &Plan, node: &NodesRow) -> bool {
    node_bindings(plan, node).any(|b| {
        b.is_prop(PropId::AccessibilityRole) && b.direct_text(plan).is_none_or(|role| role == "tab")
    })
}

fn menu(plan: &Plan, node: &NodesRow) -> bool {
    crate::admit::last_prop(plan, node, PropId::ContextPopover)
        .is_some_and(|b| !exact_apple_stamp::popovers::all_closed_words(plan, &b, str::is_empty))
}

fn drop_target(plan: &Plan, node: &NodesRow) -> bool {
    use EventKind::{Dragenter, Dragleave, Dragover, Drop};
    has_prop(plan, node, PropId::DropAccept)
        || [Drop, Dragenter, Dragover, Dragleave]
            .iter()
            .any(|&event| handles(plan, node, event))
}

fn tabs(plan: &Plan) -> impl Iterator<Item = (NodesId, NodesRow)> + '_ {
    plan.nodes.iter().enumerate().filter_map(|(i, node)| {
        let id = NodesId(i as u32);
        (is_tab(plan, &node) && !crate::admit::inactive_site(plan, id)).then_some((id, node))
    })
}

fn in_bar(plan: &Plan, node: &NodesRow) -> bool {
    enclosing_row(plan, node)
        .is_some_and(|parent| exact_core_link::select_tab_bars(plan, true, |bar| bar == parent).bar)
}

/// The scene hides a native bar when its list or a box around it stops displaying.
pub fn tab_fade(plan: &Plan, navigation: bool, reloadable: bool) -> bool {
    if !navigation || reloadable {
        return navigation;
    }
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    let hides = |id| {
        node_styles(plan, &plan.node(id)).any(|b| {
            b.is_style(StyleId::Display)
                && (plan.node(id).arm.is_some() || literal_string(plan, b.expr).is_none())
                && may_return_word(plan, &b, "none")
        })
    };
    exact_core_link::select_tab_bars(plan, true, |id| {
        hides(id) || mounts.ancestors(&plan.node(id)).into_iter().any(hides)
    })
    .bar
}

pub fn tab_menus(plan: &Plan) -> bool {
    tabs(plan).any(|(_, node)| menu(plan, &node) && in_bar(plan, &node))
}

/// Rows and drawn tabs run their context action through the link menu provider.
pub(crate) fn context_menu_actions(plan: &Plan) -> bool {
    plan.nodes.iter().enumerate().any(|(i, node)| {
        menu(plan, &node)
            && handles(plan, &node, EventKind::Contextmenu)
            && !crate::admit::inactive_site(plan, NodesId(i as u32))
    })
}

pub fn tab_contexts(plan: &Plan) -> bool {
    tabs(plan).any(|(_, node)| handles(plan, &node, EventKind::Contextmenu) && in_bar(plan, &node))
}

pub fn tab_drops(plan: &Plan) -> bool {
    tabs(plan).any(|(_, node)| drop_target(plan, &node) && in_bar(plan, &node))
}

/// The tabs that open a menu, hear a long press or take a drop.
pub(crate) fn tab_targets(plan: &Plan) -> impl Iterator<Item = NodesId> + '_ {
    tabs(plan).filter_map(|(id, node)| {
        let target = menu(plan, &node)
            || drop_target(plan, &node)
            || handles(plan, &node, EventKind::Contextmenu);
        (target && in_bar(plan, &node)).then_some(id)
    })
}
