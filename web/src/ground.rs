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

/// A short page can fill the canvas. A panel with gutters or holes cannot.
fn partial(
    plan: &Plan,
    site: NodesId,
    style: &StyleProps,
    live: bool,
    tuples: &mode::Tuples,
    media: &crate::viewport_pointer::Sheet,
) -> bool {
    crate::plan::bindings(plan, &plan.node(site)).any(|b| {
        if b.kind != BindingKind::Style {
            return false;
        }
        let id = StyleId::from_bit(b.id.into()).expect("validated style");
        let full = match id {
            BackgroundColor | ColorScheme => return media.style(site.0, id),
            Width | MaxWidth => style.get(id) == RowValue::Dimension(Dimension::Percent(100.)),
            PositionType => matches!(style.get(id), RowValue::Enum("relative" | "static")),
            Display => matches!(style.get(id), RowValue::Enum("block" | "flex" | "grid")),
            Visibility => style.get(id) == RowValue::Enum("visible"),
            BackgroundClip => style.get(id) == RowValue::Enum("border-box"),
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
            | BorderRadiusBottomLeft => style.get(id) == RowValue::Dimension(Dimension::Points(0.)),
            Opacity | ClipPath | MaskImage | Transform | Translate | Scale | Rotate | Filter => {
                return true
            }
            _ => return false,
        };
        if !full || media.style(site.0, id) || live && !fixed(plan, &b) {
            return true;
        }
        // A literal length token can change with the mode even when its binding is fixed.
        if tuples.len() == 1 || !matches!(style.get(id), RowValue::Dimension(_)) {
            return false;
        }
        let Some(value) = crate::plan::style_literal(plan, b.expr) else {
            return true;
        };
        tuples.iter().any(|&tuple| {
            !mode::read(plan, &b, &value, tuple)
                .is_ok_and(|(other, _)| other.get(id) == style.get(id))
        })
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

/// An unset or clear arm clears the canvas. A translucent arm would paint twice.
fn varies(
    plan: &Plan,
    background: &BindingsRow,
    tuples: &mode::Tuples,
    initial: ColorValue,
) -> Option<bool> {
    let mut changes = false;
    let mut scope = Scope::default();
    scope.string_choices = true;
    scope.optional_style = true;
    scope.root_background = true;
    let mut leaf = |value: &Value| {
        let value = match value {
            Value::Option(None) => {
                changes |= initial.resolve(false).a() != 0;
                return Ok(String::new());
            }
            Value::Option(Some(payload)) => payload.as_ref(),
            value => value,
        };
        for &tuple in tuples {
            let (style, _) = mode::read(plan, background, value, tuple)?;
            changes |= whole(&style).ok_or("translucent")? != initial;
        }
        Ok(String::new())
    };
    finite(plan, background.expr, &scope, &mut leaf).ok()?;
    Some(changes)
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
    if partial(plan, site, style, live, &tuples, &census.pointer) {
        return Ok(Ground::default());
    }
    let state = live && !fixed(plan, &background);
    let changing = if state || modes {
        varies(plan, &background, &tuples, initial)
    } else {
        Some(false)
    };
    let Some(changing) = changing.filter(|&changes| changes || opaque(style)) else {
        return Ok(Ground::default());
    };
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
