//! The trailing actions of a row's swipe: `scroll swipeTrailing=SwipeActions(…)` (LLP 1263.004 D12, D14).

use crate::{plan::Plan, projection::props::has_prop, scroll_start::BoxScript};
use exact_core_plan::{swipes, BindingKey};
use exact_kernel_style::PropId;
use exact_plan::NodesRow;

pub(crate) const ATTRIBUTE: &str = "data-exact-swipe";

pub(crate) const SCRIPT: BoxScript = BoxScript {
    attribute: ATTRIBUTE,
    source: include_str!("swipe-rows.js"),
    holds: |plan: &Plan, site, _| has_prop(plan, site, PropId::SwipeTrailing),
    added: "",
    ended: "end.abort();boxes.disconnect();",
};

/// The browser rests the row where its content fills it and where its last action ends. A swipe
/// past either end is not the browser's own swipe through its history.
pub(crate) const RULE: &str = concat!(
    "[data-exact-swipe]{overscroll-behavior-x:contain}",
    "[data-exact-swipe]>:first-child{scroll-snap-align:start!important}",
    "[data-exact-swipe]>:not(:first-child,:last-child){scroll-snap-align:none!important}",
    "[data-exact-swipe]>:last-child{scroll-snap-align:end!important}",
);

/// What the web does not do for the swipe of this element, and what to write instead.
pub(crate) fn refusal(plan: &exact_plan::Plan, node: &NodesRow) -> Option<[&'static str; 2]> {
    if swipes::is_delete_row(plan, node) {
        return Some([
            "The web draws no swipe for `delete`.",
            "Give the row a visible Delete button, or name the button in `swipeTrailing=SwipeActions(ids=[…])` of a `scroll`",
        ]);
    }
    let mut bindings = node.bindings.iter().map(|id| plan.binding(id));
    let trailing = bindings.find(|b| b.is_prop(PropId::SwipeTrailing));
    let Some(group) = trailing.map(|b| swipes::swipe_group(plan, &b)) else {
        return swipes::has_swipe(plan, node).then_some([
            "On the web a swipe has trailing actions.",
            "Name the buttons in `swipeTrailing=SwipeActions(ids=[…])`",
        ]);
    };
    match group {
        None => Some([
            "The web takes the actions of a swipe only from `SwipeActions`.",
            "Write `swipeTrailing=SwipeActions(ids=[…])` with the ids of the buttons",
        ]),
        Some(group) if swipes::presses_at_full_swipe(group) => Some([
            "On the web a full swipe shows the actions and presses none.",
            "Remove `allowsFullSwipe=true`",
        ]),
        Some(_) => None,
    }
}

#[cfg(test)]
mod tests;
