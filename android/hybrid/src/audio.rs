//! Opt-in `EXAU` list of the scene's `audio` elements (`LLP 1042`, `P9`).
//!
//! Only compiled with `--cfg exact_audio`. An `audio` draws nothing and an app has few of them,
//! so a frame that changes one carries them all and Android compares the list with its players.

use exact_scene::{AudioPlayback, Presentation, Snapshot, VideoMedia};

/// 4-byte magic (`"EXAU"`, little-endian) before the list's length in bytes.
pub const AUDIO_TAIL_MAGIC: u32 = 0x4558_4155;
/// Set beside the `VideoMedia` flags while a later page hides the element.
pub const AUDIO_COVERED: u32 = 1 << 6;

/// Whether another page hides the element. A sheet leaves the pages under it on screen.
fn page_covered(snapshot: &Snapshot, node: u32) -> bool {
    if !snapshot.navigation_covered(node) {
        return false;
    }
    let entries: Vec<_> = snapshot.entries().iter().map(|(entry, _)| *entry).collect();
    let above = || std::iter::successors(Some(node), |&id| snapshot.parent(id));
    let page = above().find_map(|id| entries.iter().find(|entry| entry.node == id));
    let group = page.map_or(0, |page| page.modal_group);
    let sheet = |of: u32| {
        let mut own = entries.iter().filter(|entry| entry.modal_group == of);
        own.any(|entry| entry.presentation == Presentation::Sheet as u32)
    };
    let pages = entries
        .iter()
        .filter(|entry| entry.modal_group <= group || !sheet(entry.modal_group));
    let covered = Snapshot::covered_entry_roots(pages.copied());
    above().any(|id| covered.contains(&id))
}

/// Append the list when it differs from the one Android has. A whole frame always carries it.
pub(crate) fn encode_audio_tail(
    buf: &mut Vec<u8>,
    whole: bool,
    snapshot: &Snapshot,
    sent: &mut Vec<u8>,
) {
    let mut list = Vec::new();
    for (audio, _) in snapshot.rows::<AudioPlayback>().values() {
        let node = audio.node;
        let (Some((media, src)), Some(item)) =
            (snapshot.row::<VideoMedia>(node), snapshot.item(node))
        else {
            continue;
        };
        let covered = u32::from(page_covered(snapshot, node)) * AUDIO_COVERED;
        for word in [
            node,
            item.node.generation,
            media.flags | covered,
            audio.volume.to_bits(),
            audio.rate.to_bits(),
            src.len() as u32,
        ] {
            list.extend(word.to_le_bytes());
        }
        list.extend(src.as_bytes());
    }
    if whole || list != *sent {
        buf.extend(AUDIO_TAIL_MAGIC.to_le_bytes());
        buf.extend((list.len() as u32).to_le_bytes());
        buf.extend(&list);
        *sent = list;
    }
}
