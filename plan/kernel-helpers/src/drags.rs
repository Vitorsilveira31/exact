//! What a drag timeline needs on every host that plays one (LLP 1057.003 D1).
use exact_core_plan::{
    closed_string_words, node_bindings, presentation::may_drag_along, BindingKey,
};
use exact_kernel_style::timeline::{self, AnimationRange, Axis, DragTimeline, Offset};
use exact_kernel_style::{PropId, StyleId};
use exact_plan::{BindingsRow, NodesId, NodesRow, Plan};
use std::collections::BTreeSet;

/// One reason that an element cannot name or follow a drag.
pub struct Refusal {
    pub node: NodesId,
    /// The end of the diagnostic key, after `host.<name>.`.
    pub key: &'static str,
    pub message: &'static str,
    pub hint: &'static str,
}

/// A later binding of a style replaces an earlier one.
fn last_style(plan: &Plan, node: &NodesRow, id: StyleId) -> Option<BindingsRow> {
    node_bindings(plan, node).filter(|b| b.is_style(id)).last()
}

/// Whether `test` holds for each value of a style that can take known texts only.
fn all_words(plan: &Plan, b: &BindingsRow, mut test: impl FnMut(&str) -> bool) -> bool {
    let (mut any, mut all) = (false, true);
    let closed = closed_string_words(plan, b, |word| {
        any = true;
        all &= test(word);
    });
    closed && any && all
}

/// The timelines that a style of one element names. `none` names nothing.
fn names(plan: &Plan, node: &NodesRow, id: StyleId) -> BTreeSet<String> {
    let mut names = BTreeSet::new();
    if let Some(b) = last_style(plan, node, id) {
        all_words(plan, &b, |value| {
            let name = value.split_ascii_whitespace().next();
            names.extend(name.filter(|n| n.starts_with("--")).map(str::to_owned));
            true
        });
    }
    names
}

fn all_names(plan: &Plan, id: StyleId) -> BTreeSet<String> {
    plan.nodes
        .iter()
        .flat_map(|n| names(plan, &n, id))
        .collect()
}

/// The names of the plan's drag timelines.
pub fn dragged(plan: &Plan) -> BTreeSet<String> {
    all_names(plan, StyleId::DragTimeline)
}

fn moves_source(plan: &Plan, node: &NodesRow, moves_along: impl Fn(bool) -> bool) -> bool {
    timeline::link();
    let mut moves = true;
    if let Some(b) = last_style(plan, node, StyleId::DragTimeline) {
        all_words(plan, &b, |value| {
            moves &= DragTimeline::parse(value)
                .is_some_and(|drag| drag.name.is_none() || moves_along(drag.axis == Axis::X));
            true
        });
    }
    moves
        && !node_bindings(plan, node).any(|b| {
            b.is_prop(PropId::TransformDragFor)
                || b.is_prop(PropId::HeightDragFor)
                || b.is_style(StyleId::ScrollTimelineName)
        })
}

fn ranges_over_lengths(plan: &Plan, node: &NodesRow) -> bool {
    timeline::link();
    last_style(plan, node, StyleId::AnimationRange).is_some_and(|b| {
        all_words(plan, &b, |text| {
            let edges = AnimationRange::parse(text).and_then(|r| r.0);
            edges.is_some_and(|edges| {
                (edges.iter()).all(|e| e.name.is_none() && matches!(e.offset, Offset::Px(_)))
            })
        })
    })
}

/// Each element that names a drag it does not make, or follows one it cannot.
pub fn refusals(plan: &Plan) -> Vec<Refusal> {
    check_sources(plan, |_, node, x| may_drag_along(plan, node, x),
        "Put `-exact-drag-timeline` on the element that its own `gesture` moves, such as `gesture=\"swipe(right)\"` with `-exact-drag-timeline=\"--name x\"`. A swipe moves along `x`, and `detents(translate, …)` along `y`. Use it without `scroll-timeline`, `transformDragFor` or `heightDragFor` on it.")
}

/// UIKit also moves an ancestor through a separate photo handle.
pub fn uikit_refusals(plan: &Plan) -> Vec<Refusal> {
    let targets = std::cell::LazyCell::new(|| {
        plan.nodes
            .iter()
            .enumerate()
            .filter_map(|(i, _)| {
                exact_core_plan::presentation::drag(plan, NodesId(i as u32), true)
                    .map(|(target, _)| target)
            })
            .collect::<BTreeSet<_>>()
    });
    check_sources(
        plan,
        |id, node, x| may_drag_along(plan, node, x) || targets.contains(&id),
        r#"Put `-exact-drag-timeline` on the element moved by its own `gesture` or by a descendant's `transformDragFor`. Use `x` for a swipe and `y` for vertical detents. Keep the timeline off the handle and the scroller."#,
    )
}

/// The mouse moves only a swiped element, and only horizontally.
pub fn appkit_refusals(plan: &Plan) -> Vec<Refusal> {
    check_sources(
        plan,
        |_, node, x| x && exact_core_plan::presentation::may_swipe(plan, node),
        r#"On macOS, put `-exact-drag-timeline="--name x"` on a box that moves with `gesture="swipe(right)"`."#,
    )
}

fn check_sources(
    plan: &Plan,
    moves: impl Fn(NodesId, &NodesRow, bool) -> bool,
    hint: &'static str,
) -> Vec<Refusal> {
    let dragged = dragged(plan);
    let mut out = Vec::new();
    if dragged.is_empty() {
        return out;
    }
    let scrolled = all_names(plan, StyleId::ScrollTimelineName);
    for (i, node) in plan.nodes.iter().enumerate() {
        let mut refuse = |key, message, hint| {
            let node = NodesId(i as u32);
            out.push(Refusal {
                node,
                key,
                message,
                hint,
            });
        };
        let drag = names(plan, &node, StyleId::DragTimeline);
        if !drag.is_empty() && !moves_source(plan, &node, |x| moves(NodesId(i as u32), &node, x)) {
            refuse(
                "drag-timeline",
                "No gesture on this element moves it along the axis of its drag timeline, so the timeline would stand still",
                hint,
            );
        }
        if !drag.is_disjoint(&scrolled) {
            refuse(
                "drag-timeline-name",
                "A drag timeline and a scroll timeline have the same name",
                "Give the drag and the scroller two names, and use the matching one in each `animation-timeline`.",
            );
        }
        let follows = names(plan, &node, StyleId::AnimationTimeline);
        if !follows.is_disjoint(&drag) {
            refuse(
                "drag-timeline-self",
                "An element cannot animate on its own drag, because its gesture already sets its transform and opacity",
                "Move the animation to an element inside the one that is dragged.",
            );
        }
        if !follows.is_disjoint(&dragged) && !ranges_over_lengths(plan, &node) {
            refuse(
                "drag-timeline-range",
                "An animation on a drag timeline needs an `animation-range` of two lengths",
                "Give the animated element two lengths, such as `animation-range=\"0px 64px\"`. A drag has no length to take a percentage of.",
            );
        }
    }
    out
}
