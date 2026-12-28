use crate::sites::{node_bindings, BindingKey};
use crate::support::{VISIBILITY_ID, VISIBILITY_KEY};
use crate::vocab::{NodeType, PropId, StyleId};
use alloc::{vec, vec::Vec};
use core::cell::LazyCell;
use exact_plan::{BindingKind, BindingsRow, NodesId, NodesRow, Plan};

pub fn selected(used: &crate::Counts) -> bool {
    used.contains_key(VISIBILITY_KEY)
}

pub fn declaration(b: &BindingsRow) -> bool {
    b.kind == BindingKind::Style && b.id == VISIBILITY_ID
}

/// Whether any binding of the plan sets it.
pub fn declared(p: &Plan) -> bool {
    p.bindings.iter().any(|b| declaration(&b))
}

/// Scene projection of an admitted declaration. Admission checked the value and its owner.
pub fn at(p: &Plan, id: NodesId) -> bool {
    let node = p.node(id);
    let declared = |n: &NodesRow| node_bindings(p, n).any(|b| declaration(&b));
    declared(&node)
        || node.node_type == NodeType::Text as u8
            && node.parent.is_some_and(|parent| declared(&p.node(parent)))
}

/// This checks the declaration. Callers check for children and admission
/// verifies that the label owns its frame at every mount.
pub fn passive_hidden_text(p: &Plan, n: &NodesRow) -> bool {
    n.node_type == NodeType::Text as u8 && passive(p, n, false)
}

impl<'p, const SELECT: u32> crate::Mounts<'p, SELECT> {
    /// A native caption or paragraph may draw its descendants as a single string.
    /// `leaf` answers whether an element holds nothing.
    pub fn hidden_content<'a>(
        &'a self,
        leaf: &'a dyn Fn(NodesId) -> bool,
    ) -> impl Fn(NodesId) -> bool + use<'a, 'p, SELECT> {
        let p = self.plan;
        let other = LazyCell::new(move || holds_other_content(p, leaf));
        move |id| {
            let node = p.node(id);
            let hidden = if node.node_type == NodeType::View as u8 {
                passive(p, &node, false) && !other[id.0 as usize]
            } else {
                passive_hidden_text(p, &node) && leaf(id)
            };
            hidden && self.independent(&node)
        }
    }
}

/// The elements that hold more than passive text, so none of them is a measurement box.
fn holds_other_content(p: &Plan, leaf: &dyn Fn(NodesId) -> bool) -> Vec<bool> {
    let mut other = vec![false; p.nodes.len()];
    for (i, n) in p.nodes.iter().enumerate() {
        if let Some(parent) = n.parent {
            other[parent.0 as usize] |= n.node_type != NodeType::Text as u8
                || !leaf(NodesId(i as u32))
                || !passive(p, &n, true);
        }
    }
    for id in crate::sites::mount_parents(p) {
        other[id.0 as usize] = true;
    }
    other
}

fn passive(p: &Plan, n: &NodesRow, inherited: bool) -> bool {
    if n.handlers.len != 0 {
        return false;
    }
    let (mut hidden, mut text) = (false, false);
    for b in node_bindings(p, n) {
        if declaration(&b) {
            if hidden || b.direct_text(p) != Some("hidden") {
                return false;
            }
            hidden = true;
        } else if (inherited || n.node_type == NodeType::View as u8)
            && (b.is_style(StyleId::UserSelect) || b.is_style(StyleId::LayoutTransition))
        {
            return false;
        } else if b.kind == BindingKind::Prop {
            match PropId::from_wire(b.id) {
                Some(PropId::Text) => text = true,
                Some(PropId::TestId | PropId::AccessibilityLabel | PropId::FontShorthand) => {}
                _ => return false,
            }
        }
    }
    (inherited || hidden) && (text || n.node_type == NodeType::View as u8)
}
