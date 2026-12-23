//! The browser propagates the body's background to the canvas, past a short page
//! and behind the status bar. Only the first root can supply that color (LLP 1115 D2).
use crate::expr::{finite, Scope};
use crate::projection::styles::{self, Printer};
use crate::{bindings, census::Census, mode, plan::Plan};
use exact_kernel_style::style::{ColorValue, Dimension, RowValue};
use exact_kernel_style::{
    StyleId::{self, *},
    StyleProps,
};
use exact_plan::{bytecode::is_literal, BindingKind, BindingsRow, NodesId, Value};

#[derive(Default)]
pub(crate) struct Ground {
    pub(crate) css: String,
    pub(crate) script: String,
}

fn fixed(plan: &Plan, b: &BindingsRow) -> bool {
    is_literal(plan, plan.code(b.expr))
        || bindings::fixed_value(plan, b.expr).is_some()
        || bindings::constant_value(plan, b.expr).is_some()
}

/// Only styles that can leave part of the canvas exposed need a coverage check.
fn covers(id: StyleId, style: &StyleProps) -> Option<bool> {
    let value = style.get(id);
    Some(match id {
        Width | MaxWidth => value == RowValue::Dimension(Dimension::Percent(100.)),
        PositionType => matches!(value, RowValue::Enum("relative" | "static")),
        Display => matches!(value, RowValue::Enum("block" | "flex" | "grid")),
        Visibility => value == RowValue::Enum("visible"),
        BackgroundClip => value == RowValue::Enum("border-box"),
        Top
        | Right
        | Bottom
        | Left
        | InsetBlockStart
        | InsetBlockEnd
        | InsetInlineStart
        | InsetInlineEnd
        | MarginTop
        | MarginRight
        | MarginBottom
        | MarginLeft
        | BorderRadiusTopLeft
        | BorderRadiusTopRight
        | BorderRadiusBottomRight
        | BorderRadiusBottomLeft => value == RowValue::Dimension(Dimension::Points(0.)),
        Opacity | ClipPath | MaskImage | Transform | Translate | TranslatePercent | Scale
        | Rotate | Filter | AspectRatio => false,
        _ => return None,
    })
}

fn whole(style: &StyleProps) -> Option<ColorValue> {
    let RowValue::ColorValue(color) = style.get(BackgroundColor) else {
        return None;
    };
    let [light, dark] = [false, true].map(|dark| color.resolve(dark).a());
    (light == dark && matches!(light, 0 | 255)).then_some(color)
}

pub(crate) fn opaque(style: &StyleProps) -> bool {
    whole(style).is_some_and(|color| color.resolve(false).a() == 255)
}

/// Whether each value that a style can have passes, in each of the modes.
fn always(
    plan: &Plan,
    row: &BindingsRow,
    tuples: &mode::Tuples,
    mut passes: impl FnMut(Option<&StyleProps>) -> bool,
) -> bool {
    let mut scope = Scope::default();
    scope.string_choices = true;
    scope.optional_style = true;
    scope.root_background = row.id == BackgroundColor as u16;
    let mut leaf = |value: &Value| {
        let value = match value {
            Value::Option(None) => return passes(None).then(String::new).ok_or("unset".into()),
            Value::Option(Some(payload)) => payload.as_ref(),
            value => value,
        };
        for &tuple in tuples {
            let (style, _) = mode::read(plan, row, value, tuple)?;
            passes(Some(&style)).then_some(()).ok_or("another value")?;
        }
        Ok(String::new())
    };
    finite(plan, row.expr, &scope, &mut leaf).is_ok()
}

pub(crate) fn of(
    plan: &Plan,
    site: NodesId,
    style: &StyleProps,
    live: bool,
    census: &mut Census,
) -> Result<Ground, String> {
    if census.embed.is_some() || census.fragment.is_some() {
        return Ok(Ground::default());
    }
    let node = plan.node(site);
    let Some(background) = mode::style(plan, &node, BackgroundColor) else {
        return Ok(Ground::default());
    };
    let Some(initial) = whole(style) else {
        return Ok(Ground::default());
    };
    let tuples = mode::control_tuples(plan, site);
    let modes = tuples.len() > 1;
    let fills = crate::plan::bindings(plan, &node).all(|b| {
        if b.kind != BindingKind::Style {
            return true;
        }
        let id = StyleId::from_bit(b.id.into()).expect("validated style");
        let media = census.pointer.style(site.0, id);
        if matches!(id, BackgroundColor | ColorScheme) {
            return !media;
        }
        let Some(full) = covers(id, style) else {
            return true;
        };
        if !full || media {
            return false;
        }
        let moves = modes || live && !fixed(plan, &b);
        !moves
            || always(plan, &b, &tuples, |other| {
                other.is_none_or(|s| covers(id, s) == Some(true))
            })
    });
    if !fills {
        return Ok(Ground::default());
    }
    let state = live && !fixed(plan, &background);
    let mut changing = false;
    // An unset or clear arm clears the canvas. A translucent arm would paint twice.
    if (state || modes)
        && !always(plan, &background, &tuples, |other| {
            let Some(other) = other else {
                changing |= opaque(style);
                return true;
            };
            let Some(color) = whole(other) else {
                return false;
            };
            changing |= color != initial;
            true
        })
    {
        return Ok(Ground::default());
    }
    if !changing && !opaque(style) {
        return Ok(Ground::default());
    }
    let pinned = modes && mode::has_pin(plan, site);
    // Window variables already live on the body. Share the root's declaration
    // even when a single button changes the mode without a live template.
    let window = crate::plan::style_literal(plan, background.expr)
        .filter(|_| changing && !state && !pinned && !census.development);
    let mut follow = String::new();
    let paint = if let Some(value) = window {
        let (css, _) = mode::leaf(plan, &background, &value, &tuples, census)?;
        css.text
    } else if changing || census.development {
        // Set only private variables inline so a later app stylesheet still wins.
        follow.push_str("let c=e.style.backgroundColor;");
        if pinned {
            // Resolve the pin's variable in its own scope, keeping light-dark() live in CSS.
            follow.push_str(
                "if(c.startsWith('var(--exact-mode-'))c=getComputedStyle(e).getPropertyValue(c.slice(4,-1));",
            );
        }
        follow.push_str("r.style.setProperty('--exact-ground',c||'transparent');");
        if census.development {
            "background-color:var(--exact-ground)".into()
        } else {
            let color = styles::value(style, BackgroundColor, Printer::Color, plan)?;
            format!("background-color:var(--exact-ground,{color})")
        }
    } else {
        styles::declaration(style, BackgroundColor, plan)?
    };
    let scheme = match mode::style(plan, &node, ColorScheme) {
        None => String::new(),
        Some(b) if census.development || live && !fixed(plan, &b) => {
            follow
                .push_str("r.style.setProperty('--exact-scheme',e.style.colorScheme||'inherit');");
            if census.development {
                "color-scheme:var(--exact-scheme);".into()
            } else {
                let initial = styles::value(style, ColorScheme, Printer::Keyword, plan)?;
                format!("color-scheme:var(--exact-scheme,{initial});")
            }
        }
        Some(_) => styles::declaration(style, ColorScheme, plan)?,
    };
    let css = format!("body{{{scheme}{}}}", paint.trim_end_matches(';'));
    let mut script = String::new();
    if !follow.is_empty() {
        let attrs = if pinned {
            "'style','data-exact-mode'"
        } else {
            "'style'"
        };
        script = format!("<script>{{const r=document.body,e=r.querySelector(':scope>:not(script)'),f=()=>{{{follow}}};f();new MutationObserver(f).observe(e,{{attributeFilter:[{attrs}]}});document.currentScript.remove();}}</script>");
    }
    Ok(Ground { css, script })
}
