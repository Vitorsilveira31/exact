//! The page's canvas is its root's opaque background, as a native window's is (LLP 1115 D2).
//! Browsers paint the canvas behind a phone's status bar, in the overscroll and past a short page.
//! They take it from the document's body, and the root is inside the body.
use crate::expr::{finite, Scope};
use crate::projection::styles::{self, Printer};
use crate::{bindings, mode, plan::Plan};
use exact_kernel_style::style::{ColorValue, Dimension, RowValue};
use exact_kernel_style::{
    StyleId::{self, *},
    StyleProps,
};
use exact_plan::{bytecode::is_literal, BindingsRow, NodesId, Value};
use exact_plan_kernel_helpers::bridge;

/// A root with one of these can leave part of the page uncovered, so its color stays its own.
const PARTIAL: [StyleId; 13] = [
    Width,
    MaxWidth,
    MarginTop,
    MarginRight,
    MarginBottom,
    MarginLeft,
    BorderRadiusTopLeft,
    BorderRadiusTopRight,
    BorderRadiusBottomRight,
    BorderRadiusBottomLeft,
    Opacity,
    ClipPath,
    MaskImage,
];

#[derive(Default)]
pub(crate) struct Ground {
    pub(crate) css: String,
    pub(crate) script: String,
}

/// The root's color in each appearance, when none shows what is behind it: opaque or clear.
fn whole(style: &StyleProps) -> Option<ColorValue> {
    let RowValue::ColorValue(color) = style.get(BackgroundColor) else {
        return None;
    };
    let [light, dark] = [false, true].map(|dark| color.resolve(dark).a());
    (light == dark && matches!(light, 0 | 255)).then_some(color)
}

/// Whether a choice of the root's background is translucent. The body would show it twice.
fn translucent(plan: &Plan, background: &BindingsRow) -> bool {
    let mut scope = Scope::default();
    scope.string_choices = true;
    scope.optional_style = true;
    scope.root_background = true;
    let mut leaf = |value: &Value| {
        let value = match value {
            Value::Option(None) => return Ok(String::new()),
            Value::Option(Some(payload)) => payload.as_ref(),
            value => value,
        };
        for tuple in 0..bridge::tuples(plan) {
            let (style, _) = mode::read(plan, background, value, tuple)?;
            whole(&style).ok_or("translucent")?;
        }
        Ok(String::new())
    };
    finite(plan, background.expr, &scope, &mut leaf).is_err()
}

pub(crate) fn of(
    plan: &Plan,
    site: NodesId,
    style: &StyleProps,
    live: bool,
) -> Result<Ground, String> {
    let node = plan.node(site);
    let declared = |id| mode::style(plan, &node, id);
    let fixed = |b: &BindingsRow| {
        is_literal(plan, plan.code(b.expr))
            || bindings::fixed_value(plan, b.expr).is_some()
            || bindings::constant_value(plan, b.expr).is_some()
    };
    let moves = |b: &BindingsRow| live && (bridge::tuples(plan) > 1 || !fixed(b));
    let partial = PARTIAL.into_iter().any(|id| {
        let full = matches!(id, Width | MaxWidth)
            && style.get(id) == RowValue::Dimension(Dimension::Percent(100.));
        declared(id).is_some_and(|b| !full || moves(&b))
    });
    let (Some(background), Some(color)) = (declared(BackgroundColor), whole(style)) else {
        return Ok(Ground::default());
    };
    if partial || moves(&background) && translucent(plan, &background) {
        return Ok(Ground::default());
    }
    // An edit of a development page changes the root alone, so its body only follows the root.
    let edited = plan.facts.development;
    let mut ground = Ground::default();
    if !edited && color.resolve(false).a() == 255 {
        let color = styles::value(style, BackgroundColor, Printer::Color, plan)?;
        let scheme = declared(ColorScheme)
            .map(|_| styles::declaration(style, ColorScheme, plan))
            .transpose()?
            .unwrap_or_default();
        ground.css = format!("body{{{scheme}background-color:{color}}}");
    }
    let mut follow = String::new();
    for (id, name, unset) in [
        (BackgroundColor, "backgroundColor", "transparent"),
        (ColorScheme, "colorScheme", "inherit"),
    ] {
        if declared(id).is_some_and(|b| edited || moves(&b)) {
            follow.push_str(&format!("r.style.{name}=e.style.{name}||'{unset}';"));
        }
    }
    if !follow.is_empty() {
        // Only scripts stand beside the root, which stays for the life of the page.
        ground.script = format!("<script>{{const r=document.body,e=r.querySelector(':scope>:not(script)'),f=()=>{{{follow}}};f();new MutationObserver(f).observe(e,{{attributeFilter:['style']}});}}</script>");
    }
    Ok(ground)
}
