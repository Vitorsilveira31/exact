//! The declarations whose look in a state follows a dial.
use crate::{
    modes,
    paint::hover::{Looks, StateLooks},
    sites::BindingKey,
    vocab::StyleId,
};
use alloc::{
    collections::{BTreeMap, BTreeSet},
    vec::Vec,
};
use exact_core::{layout_seam::DialSet, style_ir::StyleValue};
use exact_plan::{NodesId, Plan};

/// Each declaration with the dials that its look reads. A text colour also reaches what is
/// inside the element and has none of its own.
pub(super) fn of(p: &Plan, looks: &StateLooks) -> BTreeMap<u32, DialSet> {
    let mut reads = BTreeMap::new();
    for (node, dials) in looks.iter().flat_map(|looks| reads_of(p, looks)) {
        *reads.entry(node).or_default() |= dials;
    }
    reads
}

fn reads_of(p: &Plan, looks: &Looks) -> BTreeMap<u32, DialSet> {
    let mut reads = BTreeMap::new();
    let mut inks = BTreeMap::new();
    for (node, paint, ink) in looks.dials() {
        if paint != 0 {
            reads.insert(node, paint);
        }
        if let Some(ink) = ink {
            let token = match ink {
                StyleValue::ModeColor(token, _) => token.checked_sub(1),
                _ => None,
            };
            let row = token.and_then(|at| p.theme.get(usize::from(at)));
            inks.insert(node, row.map_or(0, |row| modes::dialled(p, &row)));
        }
    }
    if inks.values().all(|dials| *dials == 0) {
        return reads;
    }
    let inside = crate::sites::inside(p);
    let writes = |id: NodesId| {
        let mut bindings = p.node(id).bindings.iter().map(|id| p.binding(id));
        inks.contains_key(&id.0) || bindings.any(|b| b.is_style(StyleId::TextColor))
    };
    for (&node, &dials) in inks.iter().filter(|(_, dials)| **dials != 0) {
        let mut seen = BTreeSet::from([NodesId(node)]);
        let mut pending = Vec::from([NodesId(node)]);
        while let Some(id) = pending.pop() {
            *reads.entry(id.0).or_default() |= dials;
            let inner = inside.get(&id).into_iter().flatten();
            pending.extend(inner.filter(|id| !writes(**id) && seen.insert(**id)));
        }
    }
    reads
}
