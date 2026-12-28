//! The box that a popover's `position-anchor` names. The popover looks in its own repeated row,
//! then in each row around that one, then outside every row, as `anchor-scope` does on the web.
use alloc::{collections::BTreeMap, string::String, vec::Vec};
use core::iter::successors;
use exact_core::scene_delta::columns::{Set, Value};
use exact_schema::PropId;

/// The `anchor-name` and the `position-anchor` of one node.
pub type Names = [Option<String>; 2];

pub fn names(columns: &dyn Set) -> Option<Names> {
    let names = [PropId::AnchorName, PropId::PositionAnchor].map(|p| match columns.get(p as u16) {
        Some(Value::Str(name)) => name.try_string().ok(),
        _ => None,
    });
    names.iter().any(Option::is_some).then_some(names)
}

/// Each popover with the box it stands beside, from the named nodes in tree order and the
/// repeated rows around each. `above` gives the closest popover or dialog around a node.
pub fn resolve(
    nodes: &[(u32, &Names, Vec<&str>)],
    above: impl Fn(u32) -> Option<u32>,
) -> Vec<(u32, u32)> {
    let mut boxes = BTreeMap::<_, Vec<u32>>::new();
    for (node, [name, _], rows) in nodes {
        if let Some(name) = name {
            let scope = boxes.entry((name.as_str(), &rows[..])).or_default();
            scope.push(*node);
        }
    }
    let beside = nodes.iter().filter_map(|(popover, [_, name], rows)| {
        let name = name.as_deref()?;
        // A box in this popover, or in another that can be closed, is no place to stand.
        let outside = |node: u32| {
            let mut around = successors(above(*popover), |&n| above(n));
            node != *popover && above(node).is_none_or(|n| around.any(|a| a == n))
        };
        // As in CSS, the last box of a name in one scope wins.
        let find = |rows| {
            let mut named = boxes.get(&(name, rows))?.iter().rev().copied();
            named.find(|&node| outside(node))
        };
        let mut around = (0..=rows.len()).rev().map(|n| &rows[..n]);
        Some((*popover, around.find_map(find)?))
    });
    beside.collect()
}

/// `position-area` as a number for a host that places its own window: the physical side of the
/// box, 1 to 4 for top, bottom, left and right, or 0 to lie over it. The next three bits hold the
/// side toward which the popover extends from the opposite edge, or that side plus 4 in a corner.
#[cfg(all(exact_android_canvas, exact_popover_anchor))]
pub fn area(words: &str, rtl: bool) -> u32 {
    use exact_core_plan::paint::{physical_side, popover_side};
    let side = |word: &str| physical_side(popover_side(word).unwrap_or_default(), rtl);
    let (first, cross) = words.split_once(' ').unwrap_or((words, "span-all"));
    let cross = match cross.strip_prefix("span-") {
        Some(toward) => side(toward),
        None => 4 + side(cross),
    };
    side(first) | cross << 3
}
