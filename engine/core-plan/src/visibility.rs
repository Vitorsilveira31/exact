use crate::sites::{node_bindings, BindingKey};
use crate::support::{VISIBILITY_ID, VISIBILITY_KEY};
use crate::vocab::{NodeType, PropId};
use exact_plan::{BindingKind, BindingsRow, NodesRow, Plan};

pub fn selected(used: &crate::Counts) -> bool {
    used.contains_key(VISIBILITY_KEY)
}

pub fn declaration(b: &BindingsRow) -> bool {
    b.kind == BindingKind::Style && b.id == VISIBILITY_ID
}

/// Scene projection of an admitted declaration. Admission checked the value and its owner.
pub fn at(p: &Plan, id: exact_plan::NodesId) -> bool {
    node_bindings(p, &p.node(id)).any(|b| declaration(&b))
}

/// This checks the declaration. Callers check for children and admission
/// verifies that the label owns its frame at every mount.
pub fn passive_hidden_text(p: &Plan, n: &NodesRow) -> bool {
    if n.node_type != NodeType::Text as u8 || n.handlers.len != 0 {
        return false;
    }
    let (mut hidden, mut text) = (false, false);
    for b in node_bindings(p, n) {
        if declaration(&b) {
            if hidden || b.direct_text(p) != Some("hidden") {
                return false;
            }
            hidden = true;
        } else if b.kind == BindingKind::Prop {
            match PropId::from_wire(b.id) {
                Some(PropId::Text) => text = true,
                Some(PropId::TestId | PropId::AccessibilityLabel) => {}
                _ => return false,
            }
        }
    }
    hidden && text
}
