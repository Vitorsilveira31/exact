//! How each page enters and leaves (LLP 1013 D1), after the pages in the delta.
use crate::core_engine::CoreEngine;
use exact_scene::Snapshot;

pub const PAGE_MOTION_TAIL_MAGIC: u32 = u32::from_le_bytes(*b"PGMO");
/// The length of a page's movement that the platform chooses.
const UNSAID: f32 = -1.;

/// The entrance and the exit of one page: its length in milliseconds and the wire of its keyframes.
type Motion = [Option<(f32, String)>; 2];
pub(crate) type PageMotions = Vec<(u32, Motion)>;

pub(crate) fn read(snapshot: &Snapshot, engine: &CoreEngine) -> PageMotions {
    let entries = snapshot.entries().into_iter();
    entries
        .map(|(entry, _)| entry.node)
        .filter(|&node| node != 0)
        .map(|node| (node, engine.page_motion(node)))
        .filter(|(_, motion)| motion.iter().any(Option::is_some))
        .collect()
}

pub(crate) fn encode(buf: &mut Vec<u8>, pages: &PageMotions) {
    if pages.is_empty() {
        return;
    }
    buf.extend_from_slice(&PAGE_MOTION_TAIL_MAGIC.to_le_bytes());
    buf.extend_from_slice(&(pages.len() as u32).to_le_bytes());
    for (node, motion) in pages {
        buf.extend_from_slice(&node.to_le_bytes());
        for part in motion {
            let (length, wire) = match part {
                Some((length, wire)) => (*length, wire.as_str()),
                None => (UNSAID, ""),
            };
            buf.extend_from_slice(&length.to_le_bytes());
            buf.extend_from_slice(&(wire.len() as u32).to_le_bytes());
            buf.extend_from_slice(wire.as_bytes());
        }
    }
}
