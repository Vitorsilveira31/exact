//! Send the rows of a side table whose text the canvas paints for the scheme of its node.

use crate::delta::{push_str, MASK_ALL, MASK_PAINT};
use exact_scene::{Revision, Side, Snapshot, Table};
use std::{
    borrow::Cow,
    collections::{BTreeMap, BTreeSet},
};

/// The rows of one table that the canvas holds, each with whether it was sent for the dark scheme.
pub(crate) type Schemes = BTreeMap<u32, bool>;

/// What changed since the last delta.
pub(crate) struct Changes<'a> {
    pub whole: bool,
    pub rev: Option<&'a Revision>,
    pub nodes: &'a [(u32, u8)],
    pub dark: bool,
    pub ignore_colour_scope: bool,
}

/// Append `magic`, the nodes that lost their row, then each new row as its node, its scheme and
/// its text. A table without a change appends nothing.
pub(crate) fn encode<R: Side>(
    buf: &mut Vec<u8>,
    magic: [u8; 4],
    snapshot: &Snapshot,
    schemes: &mut Schemes,
    changes: &Changes<'_>,
    text: impl Fn(&str) -> Cow<'_, str>,
) {
    let mut removals = BTreeSet::new();
    if changes.whole {
        schemes.clear();
    }
    let rev = changes.rev.filter(|_| !changes.whole);
    for removal in rev.iter().flat_map(|r| &r.removals) {
        let id = removal.key as u32;
        let of = Table::of(removal.table);
        if (of == Some(R::TABLE) || of == Some(Table::Node))
            && snapshot.row::<R>(id).is_none()
            && schemes.remove(&id).is_some()
        {
            removals.insert(id);
        }
    }

    let mut upserts = BTreeMap::new();
    let mut consider = |id, force: bool| {
        let Some((_, wire)) = snapshot.row::<R>(id) else {
            return;
        };
        let dark = crate::material::effective_dark(
            snapshot,
            id,
            changes.dark,
            changes.ignore_colour_scope,
        );
        if schemes.insert(id, dark) != Some(dark) || force {
            upserts.insert(id, (dark, wire));
        }
    };
    for row in changes.rev.iter().flat_map(|r| R::rows(r)) {
        consider(row.key() as u32, true);
    }
    for &(id, mask) in changes.nodes {
        if mask & MASK_PAINT != 0 {
            consider(id, mask == MASK_ALL);
        }
    }
    if upserts.is_empty() && removals.is_empty() {
        return;
    }

    buf.extend_from_slice(&magic);
    buf.extend_from_slice(&(removals.len() as u32).to_le_bytes());
    for id in removals {
        buf.extend_from_slice(&id.to_le_bytes());
    }
    buf.extend_from_slice(&(upserts.len() as u32).to_le_bytes());
    for (id, (dark, wire)) in upserts {
        buf.extend_from_slice(&id.to_le_bytes());
        buf.push(u8::from(dark));
        push_str(buf, &text(wire));
    }
}
