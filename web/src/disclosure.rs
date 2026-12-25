//! A `details` whose state the app holds. The browser draws it, moves focus and reads it out. The
//! press handler of its `summary` runs the app's `toggle` action.

use crate::{
    plan::Plan,
    projection::props::{self, Printer},
};
use exact_kernel_style::{NodeType, PropId};
use exact_plan::{NodesId, NodesRow};

/// HTML's `open` on the element, and the committed state on its summary for the script to compare.
pub(crate) fn attribute(id: PropId, tag: &str) -> Option<(&'static str, Printer)> {
    match (id, tag) {
        (PropId::AccessibilityExpanded, "details") => Some(("open", Printer::Presence)),
        (PropId::AccessibilityExpanded, "summary") => Some(("data-exact-open", Printer::Boolean)),
        _ => None,
    }
}

pub(crate) fn summary(plan: &exact_plan::Plan, id: NodesId) -> bool {
    props::direct(plan, id.0 as usize, PropId::SemanticTag) == Some("summary")
}

/// Whether the node is text that stands beside the browser's disclosure marker.
pub(crate) fn label(plan: &Plan, node: &NodesRow) -> bool {
    node.node_type == NodeType::Text as u8
        && crate::mode::parent(plan, node).is_some_and(|parent| summary(plan, parent))
}

/// Whether the node is the summary of a disclosure that the app opens and closes.
pub(crate) fn held(plan: &Plan, site: usize) -> bool {
    props::has_prop(plan, site, PropId::AccessibilityExpanded)
        && summary(plan, NodesId(site as u32))
}

/// Whether a template of the page's scripts holds one.
pub(crate) fn selected(plan: &Plan) -> bool {
    plan.view_nodes().any(|(site, node)| {
        held(plan, site) && crate::regions::included(plan, node.parent, node.arm)
    })
}

/// What a page that sleeps until the first press adds to its list of buttons.
pub(crate) const PRESSED: &str = ",summary[data-exact-open]";

pub(crate) fn install(arguments: &str) -> String {
    format!(
        "({})({arguments});",
        crate::events::compact_script(include_str!("disclosure.js"))
    )
}
