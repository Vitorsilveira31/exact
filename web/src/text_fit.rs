//! `text-fit` on a text that wraps. Browsers shrink only a line that does not wrap (CSS Text 5
//! §8.2), so a script finds the size there.

use crate::{mode, plan::Plan, scroll_start::BoxScript};
use exact_kernel_style::{style::space::f32_row, NodeType, StyleId, StyleValue};
use exact_plan::{BindingsRow, NodesId, NodesRow};

pub(crate) const ATTRIBUTE: &str = "data-exact-text-fit";

pub(crate) const SCRIPT: BoxScript = BoxScript {
    attribute: ATTRIBUTE,
    source: include_str!("text-fit.js"),
    holds: wraps,
    added: "const boxes=new MutationObserver(change);\
        boxes.observe(root,{childList:true,subtree:true,characterData:true,attributeFilter:['style','class']});\
        boxes.observe(document.documentElement,{attributeFilter:['style','class']});\
        settle=()=>boxes.takeRecords();",
    ended: "known.clear();sizes.disconnect();boxes.disconnect();document.fonts.removeEventListener('loading',loading);",
};

/// Whether the node is a text that can wrap and shrink. Both properties inherit. The runs of a
/// paragraph shrink with it.
pub(crate) fn wraps(plan: &Plan, site: usize, node: &NodesRow) -> bool {
    let text = |node: &NodesRow| node.node_type == NodeType::Text as u8;
    if !text(node) || mode::parent(plan, node).is_some_and(|id| text(&plan.node(id))) {
        return false;
    }
    let inherited = |style| -> Option<BindingsRow> {
        mode::ancestry(plan, Some(NodesId(site as u32)))
            .find_map(|id| mode::style(plan, &plan.node(id), style))
    };
    let literal = |row: BindingsRow| crate::plan::literal_string(plan, row.expr);
    let can_shrink = |row| {
        let limit =
            literal(row).and_then(|value| f32_row(&StyleValue::Text(value.into()), StyleId::Fit));
        !matches!(limit, Some(Ok(100.0)))
    };
    inherited(StyleId::Fit).is_some_and(can_shrink)
        && !inherited(StyleId::WhiteSpace)
            .and_then(literal)
            .is_some_and(|value| value.trim() == "nowrap")
}

#[cfg(test)]
mod tests;
