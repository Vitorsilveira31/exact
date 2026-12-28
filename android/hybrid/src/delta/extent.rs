//! How far the content of a scroller reaches.

use crate::MAX_SCENE_DEPTH;
use exact_scene::{flag, Revision, Snapshot};
use std::collections::BTreeSet;

pub(super) fn scroll_extent(snap: &Snapshot, item: &exact_scene::Item) -> (f32, f32) {
    let (w, h) = snap
        .row::<exact_scene::ScrollExtent>(item.node.node)
        .map_or((0., 0.), |(e, _)| (e.width, e.height));
    if w > 0. && h > 0. {
        return (w, h);
    }
    let (iw, ih) = child_extent(snap, &item.children, 0., 0.);
    (if w > 0. { w } else { iw }, if h > 0. { h } else { ih })
}

fn child_extent(snap: &Snapshot, ids: &[u32], ox: f32, oy: f32) -> (f32, f32) {
    let mut mw = 0.0f32;
    let mut mh = 0.0f32;
    for &id in ids {
        let Some(item) = snap.item(id) else {
            continue;
        };
        let x = ox + item.node.x;
        let y = oy + item.node.y;
        mw = mw.max(x + item.node.width);
        mh = mh.max(y + item.node.height);
        if item.node.flags & flag::SCROLLS == 0 && !item.children.is_empty() {
            let (iw, ih) = child_extent(snap, &item.children, x, y);
            mw = mw.max(iw);
            mh = mh.max(ih);
        }
    }
    (mw, mh)
}

/// The scrollers that hold a changed node, or are one.
pub(super) fn scrolls_around(snap: &Snapshot, rev: &Revision) -> BTreeSet<u32> {
    let mut found = BTreeSet::new();
    for n in &rev.nodes {
        let mut cur = n.node;
        for _ in 0..MAX_SCENE_DEPTH {
            if let Some(item) = snap.item(cur) {
                if item.node.flags & flag::SCROLLS != 0 {
                    found.insert(cur);
                }
            }
            match snap.parent(cur) {
                Some(parent) if parent != 0 => cur = parent,
                _ => break,
            }
        }
    }
    found
}
