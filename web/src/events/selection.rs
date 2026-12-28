//! What a plan asks of the script that delivers selections (`selection.js`).

use super::{dataset_mentions, handles};
use exact_plan::{EventKind, NodesRow, Plan};

pub(crate) fn source_selection(plan: &Plan, node: &NodesRow) -> bool {
    use exact_kernel_style::NodeType;
    node.node_type != NodeType::Text as u8
        && node.node_type != NodeType::TextInput as u8
        && handles(plan, node, EventKind::Selectionchange)
        && node
            .bindings
            .iter()
            .any(|id| dataset_mentions(plan, &plan.binding(id), "markdown-source"))
}

pub(crate) fn selects_source(plan: &Plan) -> bool {
    plan.handlers
        .iter()
        .any(|h| h.event == EventKind::Selectionchange)
        && plan.nodes.iter().any(|node| source_selection(plan, &node))
}

/// Whether a text that reports its selection can draw tables.
pub(crate) fn selects_tables(plan: &Plan) -> bool {
    let selection = EventKind::Selectionchange;
    plan.handlers.iter().any(|h| h.event == selection)
        && plan.nodes.iter().any(|node| {
            handles(plan, &node, selection)
                && (node.bindings.iter())
                    .any(|id| dataset_mentions(plan, &plan.binding(id), "markdown-tables"))
        })
}

/// Whether a styled editor has a `select`, which gets the formats at its selection.
pub(crate) fn selects_formats(plan: &Plan) -> bool {
    use exact_kernel_style::{NodeType, PropId};
    let styled = |node: &NodesRow| {
        node.bindings.iter().map(|id| plan.binding(id)).any(|b| {
            b.kind == exact_plan::BindingKind::Prop
                && [PropId::Atoms as u16, PropId::Markup as u16].contains(&b.id)
        })
    };
    plan.handlers.iter().any(|h| h.event == EventKind::Select)
        && plan.nodes.iter().any(|node| {
            node.node_type == NodeType::TextInput as u8
                && handles(plan, &node, EventKind::Select)
                && styled(&node)
        })
}
