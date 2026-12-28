//! `-exact-scroll-clip-margin` on a sideways `scroll` (LLP 1172.002 E7): its content shows past
//! the top and bottom edges, and the space there still belongs to the page.
//!
//! A browser clips both axes of a scroller at its padding edge, so the padding grows by the margin
//! and a negative margin gives the space back to the layout. The scroller itself takes no pointer.
//! Its cards do, and `::before` takes it between them: a box the size of the authored scrollport
//! that sticks to it. In a flex row this box can be as wide as the port and take no space, which is
//! why the cards have to be the row's own children.
use crate::census::Census;
use crate::mode::dom_parent;
use crate::plan::{first_prop, first_style, scalar_literal, Plan};
use crate::viewport_pointer::Sheet;
use exact_kernel_style::{PropId, StyleId};
use exact_plan::{NodesId, NodesRow, Value};
use std::fmt::Write;

pub(crate) const ATTRIBUTE: &str = "data-exact-scroll-clip";
const CSS: &str = "[data-exact-scroll-clip]{pointer-events:none}:where([data-exact-scroll-clip]>*){pointer-events:auto}[data-exact-scroll-clip]::before{content:\"\";position:sticky;flex:none;align-self:stretch;pointer-events:auto}";

/// The margin of a `scroll` that has one. A margin of 0 widens nothing.
pub(crate) fn margin(plan: &exact_plan::Plan, node: &NodesRow) -> Option<f64> {
    let margin = first_prop(plan, node, PropId::ScrollClipMargin)?;
    match scalar_literal(plan, margin.expr)? {
        Value::Number(n) if n > 0. => Some(n),
        _ => None,
    }
}

fn sites<'a>(plan: &'a exact_plan::Plan) -> impl Iterator<Item = (usize, NodesRow, f64)> + 'a {
    plan.nodes
        .iter()
        .enumerate()
        .filter_map(move |(site, node)| Some((site, node, margin(plan, &node)?)))
}

/// A literal length as CSS reads it, or `0px` without one.
fn length(plan: &Plan, node: &NodesRow, id: StyleId) -> Option<String> {
    let Some(binding) = first_style(plan, node, id) else {
        return Some("0px".into());
    };
    match scalar_literal(plan, binding.expr)? {
        Value::Number(n) => Some(format!("{n}px")),
        value => {
            let text = value.as_str()?.trim();
            let number = text.trim_end_matches(|c: char| c.is_ascii_lowercase() || c == '%');
            let unit = &text[number.len()..];
            number.parse::<f64>().ok()?;
            match unit {
                "" => Some(format!("{number}px")),
                "px" | "rem" | "em" | "%" => Some(text.into()),
                _ => None,
            }
        }
    }
}

pub(crate) fn css(plan: &Plan) -> String {
    use StyleId::*;
    let mut css = String::new();
    for (site, node, margin) in sites(plan) {
        let of = |id| length(plan, &node, id).unwrap_or_default();
        if css.is_empty() {
            css.push_str(CSS);
        }
        let (top, bottom) = (of(PaddingTop), of(PaddingBottom));
        let (above, below) = (of(MarginTop), of(MarginBottom));
        let (left, right, gap) = (of(PaddingLeft), of(PaddingRight), of(ColumnGap));
        // A sticky box keeps to the content box, so its insets let it over the padding.
        let _ = write!(
            css,
            "[{ATTRIBUTE}=\"{site}\"]{{padding-block:calc({top} + {margin}px) calc({bottom} + {margin}px)!important;\
             margin-block:calc({above} - {margin}px) calc({below} - {margin}px)!important}}\
             [{ATTRIBUTE}=\"{site}\"]::before{{width:calc(100% + {left} + {right});\
             margin-inline:calc(-1*({left} + {right})) calc(-100% - {gap});left:calc(-1*{left});right:calc(-1*{right})}}"
        );
    }
    css
}

pub(crate) fn admit(plan: &Plan, census: &mut Census) {
    for (site, node, _) in sites(plan) {
        if let Err((at, why)) = check(plan, &census.pointer, site, &node) {
            census.refuse(
                format!("node:{at}"),
                format!("-exact-scroll-clip-margin: {why}"),
            );
        }
    }
}

fn check(
    plan: &Plan,
    pointer: &Sheet,
    site: usize,
    node: &NodesRow,
) -> Result<(), (usize, &'static str)> {
    use StyleId::*;
    // A style that depends on the pointer has a media rule and no single value.
    let word = |at: usize, id, absent: bool, words: &[&str]| {
        first_style(plan, &plan.node(NodesId(at as u32)), id).map_or(absent, |b| {
            !pointer.style(at as u32, id)
                && scalar_literal(plan, b.expr)
                    .is_some_and(|v| v.as_str().is_some_and(|v| words.contains(&v)))
        })
    };
    let refuse = |why| Err((site, why));
    if !word(site, OverflowX, false, &["auto", "scroll"]) {
        return refuse("a browser widens the clip of a sideways `scroll` only. Remove it, and leave room for the shadow inside this `scroll` with `padding-left` and `padding-right`");
    }
    if !word(site, Display, false, &["flex"])
        || !word(site, FlexDirection, true, &["row"])
        || !word(site, FlexWrap, true, &["nowrap"])
        || !word(
            site,
            JustifyContent,
            true,
            &["normal", "start", "flex-start", "center", "end", "flex-end"],
        )
    {
        return refuse("the cards have to be the `scroll`'s own children for a drag between two of them to move it. Write `scroll display=\"flex\" flex-direction=\"row\"` with the `gap` on it and no `row` inside, or remove `-exact-scroll-clip-margin` and leave room for the shadow with `padding-top` and `padding-bottom`");
    }
    if !word(site, ScrollbarWidth, false, &["none"]) {
        return refuse("a scrollbar would stand in the space below the cards, where the mouse cannot take hold of it. Write `scrollbar-width=\"none\"` on the `scroll`");
    }
    let bordered = [
        BorderWidthTop,
        BorderWidthRight,
        BorderWidthBottom,
        BorderWidthLeft,
        BorderStyleTop,
        BorderStyleRight,
        BorderStyleBottom,
        BorderStyleLeft,
    ];
    let shown = [
        BackgroundColor,
        BackgroundImage,
        BoxShadow,
        OutlineWidth,
        OutlineStyle,
        BackdropFilter,
        ClipPath,
        MaskImage,
        PointerEvents,
    ];
    if (bordered.iter().chain(&shown)).any(|&id| first_style(plan, node, id).is_some())
        || !word(site, BoxSizing, true, &["content-box"])
    {
        return refuse("the `scroll`'s own box grows by the margin in a browser. Put its background, border, shadow, mask, `box-sizing` and `pointer-events` on a box around it");
    }
    let lengths = [
        PaddingTop,
        PaddingRight,
        PaddingBottom,
        PaddingLeft,
        MarginTop,
        MarginBottom,
        ColumnGap,
    ];
    let known = |id| {
        // A percentage of these would resolve against another box on `::before`.
        let sideways = matches!(id, PaddingLeft | PaddingRight | ColumnGap);
        length(plan, node, id).is_some_and(|l| !(sideways && l.contains('%')))
            && !pointer.style(site as u32, id)
    };
    let logical = [PaddingInlineStart, PaddingInlineEnd];
    if !lengths.into_iter().all(known)
        || logical
            .iter()
            .any(|&id| first_style(plan, node, id).is_some())
    {
        return refuse("the page's rule adds the margin to the `scroll`'s own padding, margin and gap. Write each as a literal length such as 12 or \"1rem\", with `padding-left` and `padding-right` for the sides");
    }
    for (at, child) in plan.nodes.iter().enumerate() {
        let inside = dom_parent(plan, child.parent, child.arm) == Some(NodesId(site as u32));
        if inside && !word(at, PositionType, true, &["static", "relative", "sticky"]) {
            return Err((at, "a browser places this box from the widened edge. Put it in a box of its own inside the `scroll`, with `position=\"relative\"`"));
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests;
