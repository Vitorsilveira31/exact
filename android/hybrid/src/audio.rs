//! Opt-in `EXAU` list of the scene's `audio` elements (`LLP 1042`, `P9`).
//!
//! Only compiled with `--cfg exact_audio`. An `audio` draws nothing and an app has few of them,
//! so a frame that changes one carries them all and Android compares the list with its players.

use exact_scene::{AudioPlayback, Snapshot, VideoMedia};

/// 4-byte magic (`"EXAU"`, little-endian) before the list's length in bytes.
pub const AUDIO_TAIL_MAGIC: u32 = 0x4558_4155;
/// Set beside the `VideoMedia` flags while a later page hides the element.
pub const AUDIO_COVERED: u32 = 1 << 6;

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
        let covered = u32::from(snapshot.navigation_covered(node)) * AUDIO_COVERED;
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
