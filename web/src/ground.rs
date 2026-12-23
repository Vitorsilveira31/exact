//! The page's canvas is its root's opaque background, as a native window's is (LLP 1115 D2).
//! Browsers paint the canvas behind a phone's status bar, in the overscroll and past a short page.
//! They take it from the document's body, and the root is inside the body.
use crate::control_emission::pick;
use crate::expr::{finite, Scope};
use crate::projection::styles::{self, Printer};
use crate::{bindings, mode, plan::Plan};
use exact_kernel_style::style::{ColorValue, Dimension, RowValue};
use exact_kernel_style::{
    StyleId::{self, *},
    StyleProps,
};
use exact_plan::{
    bytecode::is_literal, BindingKind, BindingsId, BindingsRow, NodesId, NodesRow, Value,
};
use exact_plan_kernel_helpers::bridge;

/// Whether a root with this value of the style covers the page, with nothing behind it to see.
fn covers(id: StyleId, style: &StyleProps) -> bool {
    let value = style.get(id);
    match id {
        Width | MaxWidth => value == RowValue::Dimension(Dimension::Percent(100.)),
        MarginTop | MarginRight | MarginBottom | MarginLeft | Top | Right | Bottom | Left => {
            value == RowValue::Dimension(Dimension::Points(0.))
        }
        PositionType => value != RowValue::Enum("absolute"),
        Display => value != RowValue::Enum("none"),
        InsetBlockStart
        | InsetBlockEnd
        | InsetInlineStart
        | InsetInlineEnd
        | Translate
        | TranslatePercent
        | Scale
        | Rotate
        | Animation
        | AspectRatio
        | BorderRadiusTopLeft
        | BorderRadiusTopRight
        | BorderRadiusBottomRight
        | BorderRadiusBottomLeft
        | Opacity
        | Visibility
        | Filter
        | ClipPath
        | MaskImage
        | BackgroundClip
        | PressScale
        | PressOpacity
        | PressOpacityTo
        | PressBackgroundColor => false,
        _ => true,
    }
}

#[derive(Default)]
pub(crate) struct Ground {
    pub(crate) css: String,
    pub(crate) script: String,
}

/// Whether the browser makes the element as wide as the page. It sizes a picture, a control or a
/// run of text by what is in it.
fn wide(plan: &Plan, node: &NodesRow) -> bool {
    let element = crate::projection::nodes::plan_element(plan, node);
    element.is_ok_and(|(tag, _)| {
        matches!(
            tag.as_str(),
            "div"
                | "main"
                | "section"
                | "article"
                | "aside"
                | "nav"
                | "header"
                | "footer"
                | "form"
                | "ul"
                | "ol"
                | "li"
                | "h1"
                | "h2"
                | "h3"
                | "h4"
                | "h5"
                | "h6"
        )
    })
}

/// The styles that an element has only while it is hovered or focused.
fn looks<'a>(plan: &'a Plan, site: NodesId) -> impl Iterator<Item = BindingsRow> + 'a {
    let own = plan.looks.iter().filter(move |look| look.node == site);
    own.flat_map(|look| look.bindings.iter())
        .map(|id| plan.binding(id))
}

/// The root's color in each appearance, when none shows what is behind it: opaque or clear. A
/// root that `fades` between two colors shows it on the way to a clear one.
fn whole(style: &StyleProps, fades: bool) -> Option<ColorValue> {
    let RowValue::ColorValue(color) = style.get(BackgroundColor) else {
        return None;
    };
    let [light, dark] = [false, true].map(|dark| color.resolve(dark).a());
    (light == dark && (light == 255 || light == 0 && !fades)).then_some(color)
}

/// Whether each value that a style can have passes, in each of the modes.
fn always(
    plan: &Plan,
    row: &BindingsRow,
    tuples: &mode::Tuples,
    passes: &dyn Fn(&StyleProps) -> bool,
) -> bool {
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
        for &tuple in tuples {
            let (style, _) = mode::read(plan, row, value, tuple)?;
            passes(&style).then_some(()).ok_or("another value")?;
        }
        Ok(String::new())
    };
    finite(plan, row.expr, &scope, &mut leaf).is_ok()
}

/// In which modes the page takes this value of a style. Only the root's background gives it any.
pub(crate) fn takes(plan: &Plan, binding: usize, value: &Value) -> Vec<bool> {
    let id = BindingsId(binding as u32);
    let row = plan.binding(id);
    let root = |node: &NodesRow| {
        node.parent.is_none() && node.arm.is_none() && node.bindings.iter().any(|own| own == id)
    };
    let root = plan.nodes.iter().find(root);
    let Some(root) = root.filter(|_| row.id == BackgroundColor as u16) else {
        return Vec::new();
    };
    let fades = mode::style(plan, &root, Transition).is_some();
    let takes = |tuple| {
        mode::read(plan, &row, value, tuple).is_ok_and(|(style, _)| whole(&style, fades).is_some())
    };
    (0..bridge::tuples(plan)).map(takes).collect()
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
    let tuples = mode::control_tuples(plan, site);
    let moves = |b: &BindingsRow| live && (tuples.len() > 1 || !fixed(b));
    let holds = |b: &BindingsRow, passes: &dyn Fn(&StyleProps) -> bool| {
        passes(style) && (!moves(b) || always(plan, b, &tuples, passes))
    };
    // The body would show through a translucent root, and where a smaller one ends.
    let fills = wide(plan, &node)
        && crate::plan::bindings(plan, &node).all(|b| {
            let id = StyleId::from_bit(b.id.into()).filter(|_| b.kind == BindingKind::Style);
            id.is_none_or(|id| holds(&b, &|style| covers(id, style)))
        })
        && looks(plan, site).all(|b| {
            StyleId::from_bit(b.id.into()).is_some_and(|id| {
                id != BackgroundColor && always(plan, &b, &tuples, &|style| covers(id, style))
            })
        });
    let fades = declared(Transition).is_some();
    let (Some(background), Some(color)) = (declared(BackgroundColor), whole(style, fades)) else {
        return Ok(Ground::default());
    };
    if !fills || !holds(&background, &|style| whole(style, fades).is_some()) {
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
    // The colors of a mode that the root itself selects have their values on the root alone.
    let pinned = tuples.len() > 1 && mode::has_pin(plan, site);
    let value = pick(
        pinned,
        ".replace(/var\\((--[^,)]+).*\\)/,(all,name)=>getComputedStyle(e).getPropertyValue(name)||all)",
    );
    let mut follow = String::new();
    for (id, name, unset) in [
        (BackgroundColor, "backgroundColor", "transparent"),
        (ColorScheme, "colorScheme", "inherit"),
    ] {
        if declared(id).is_some_and(|b| edited || moves(&b)) {
            follow.push_str(&format!("r.style.{name}=e.style.{name}{value}||'{unset}';"));
        }
    }
    if !follow.is_empty() {
        let mode = pick(pinned, ",'data-exact-mode'");
        // Only scripts stand beside the root, which stays for the life of the page.
        ground.script = format!("<script>{{const r=document.body,e=r.querySelector(':scope>:not(script)'),f=()=>{{{follow}}};f();new MutationObserver(f).observe(e,{{attributeFilter:['style'{mode}]}});}}</script>");
    }
    Ok(ground)
}
