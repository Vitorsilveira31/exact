//! Lazy virtualized row materialization and same-frame slot recycling helpers.
use crate::list_window::Window;
use crate::plan::Plan;
use exact_kernel_style::{NodeType, PropId};
use exact_plan::{BindingKind, EventKind, NodesId, NodesRow, Opcode};

pub(super) fn classify(
    plan: &Plan,
    arm: exact_plan::ArmsId,
    row: &NodesRow,
    root: usize,
    region: &exact_plan::RegionsRow,
    fragments: bool,
) -> (bool, bool) {
    let parent = Some(NodesId(root as u32));
    // Any deeper descendant must first pass through a child or a region.
    let composite = plan.nodes_at(parent, row.arm).next().is_some()
        || plan
            .regions
            .iter()
            .any(|r| r.parent == parent && r.arm == row.arm);
    let pages = crate::derive::page_view(plan, region.subject).is_some();
    let item_only_key = if pages {
        // A key that captures a parent or reactive value can change in the retained prefix.
        exact_core_regions::template::delivered::own(plan.code(region.key))
    } else {
        [
            Opcode::LoadSlot,
            Opcode::LoadResource,
            Opcode::LoadDerive,
            Opcode::LoadBound,
        ]
        .into_iter()
        .all(|op| crate::active::access(plan, region.key, op).is_empty())
    };
    let lazy = (composite && (!fragments || item_only_key) || pages && item_only_key)
        && !arm_has_owned(plan, arm);
    (lazy, item_only_key)
}

pub(super) fn special(plan: &Plan, node: &NodesRow) -> bool {
    !matches!(
        NodeType::from_wire(node.node_type),
        Some(NodeType::View | NodeType::Text | NodeType::Pressable | NodeType::Image)
    ) || node.handlers.len > 1
        || plan.events(node).any(|event| event != EventKind::Press)
        || crate::active::events::form(plan, node)
        || plan.facts.drawings.admits(plan, node)
        || plan.facts.worlds.admits(plan, node)
        || crate::plan::bindings(plan, node).any(|b| {
            b.kind == BindingKind::Prop
                && (b.id == PropId::Autofocus as u16 || b.id == PropId::Mode as u16)
        })
}

pub(super) fn image(plan: &Plan, node: &NodesRow) -> bool {
    NodeType::from_wire(node.node_type) == Some(NodeType::Image)
        && crate::plan::bindings(plan, node).any(|b| {
            b.kind == BindingKind::Prop
                && b.id == PropId::ImageSource as u16
                && !exact_plan::bytecode::is_literal(plan, plan.code(b.expr))
        })
}

fn arm_has_owned(plan: &Plan, root: exact_plan::ArmsId) -> bool {
    let inside = |arm| plan.arm_path(arm).any(|(id, _)| id == root);
    plan.slots.iter().any(|slot| inside(slot.owner)) || plan.timed_arms().contains(&root)
}

pub(crate) fn lazy_parent(
    plan: &Plan,
    parent: Option<NodesId>,
    has_outlet: bool,
) -> Option<Window> {
    let p = parent?;
    if has_outlet && crate::resource::navigation_shell(plan, p) {
        return None;
    }
    crate::list_window::pitch(plan, p).filter(|w| w.lazy)
}

#[cfg(test)]
#[path = "list_window_lazy_tests.rs"]
mod tests;
