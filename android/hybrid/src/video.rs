//! Opt-in `EXVD` video-node delta wire tail for `android/hybrid` (`LLP 1042`, `P9`).
//!
//! Only compiled when `--cfg exact_video` is enabled (and `exact_native` carries
//! `Table::VideoMedia`), keeping zero video bytes on non-video Android APKs.

use exact_scene::{Kind, Revision, Snapshot, Table, VideoMedia};
use std::collections::{BTreeMap, BTreeSet};

/// 4-byte magic (`"EXVD"`, little-endian) identifying the trailing video table in a delta frame.
pub const VIDEO_TAIL_MAGIC: u32 = 0x4558_5644;

/// Decoded video row emitted over the `EXVD` delta tail.
#[derive(Clone, Debug, PartialEq)]
pub struct VideoTailRow {
    pub node: u32,
    pub flags: u32,
    pub fit: u8,
    /// `VideoMedia`'s volume, rate and position.
    pub playback: [f32; 3],
    pub src: String,
}

/// Decoded `EXVD` delta tail payload.
#[derive(Clone, Debug, PartialEq)]
pub struct VideoTail {
    pub whole: bool,
    pub upserts: Vec<VideoTailRow>,
    pub removals: Vec<u32>,
}

/// Encode incremental or whole `VideoMedia` rows into `buf` as an `EXVD` tail block.
///
/// A whole frame lists every mounted video. A delta lists changes and removals.
/// Both omit the tail when there are no rows to send.
pub(crate) fn encode_video_tail(
    buf: &mut Vec<u8>,
    whole: bool,
    rev: Option<&Revision>,
    snapshot: &Snapshot,
    node_entries: &[(u32, u8)],
    live_videos: &mut BTreeSet<u32>,
) {
    let mut upserts = BTreeMap::new();
    let mut removals = BTreeSet::new();
    // An `audio` has this row too, and `audio.rs` sends it.
    let video = |id: u32| {
        #[cfg(exact_audio)]
        if snapshot.row::<exact_scene::AudioPlayback>(id).is_some() {
            return None;
        }
        snapshot.row::<VideoMedia>(id)
    };

    if whole {
        live_videos.clear();
    } else if let Some(rev) = rev {
        for row in &rev.videos {
            if let Some(media) = video(row.node) {
                live_videos.insert(row.node);
                upserts.insert(row.node, media);
            }
        }
        for r in &rev.removals {
            if r.table == Table::VideoMedia as u32 || r.table == Table::Node as u32 {
                let id = r.key as u32;
                if live_videos.contains(&id) && snapshot.row::<VideoMedia>(id).is_none() {
                    live_videos.remove(&id);
                    removals.insert(id);
                }
            }
        }
    }
    for &(id, _) in node_entries {
        let Some(item) = snapshot.item(id) else {
            continue;
        };
        if item.node.kind != Kind::Video as u32 {
            continue;
        }
        if let Some(media) = video(id) {
            if live_videos.insert(id) {
                upserts.insert(id, media);
            }
        }
    }
    if upserts.is_empty() && removals.is_empty() {
        return;
    }

    buf.extend_from_slice(&VIDEO_TAIL_MAGIC.to_le_bytes());
    buf.push(u8::from(whole));
    buf.extend_from_slice(&(removals.len() as u32).to_le_bytes());
    for id in removals {
        buf.extend_from_slice(&id.to_le_bytes());
    }
    buf.extend_from_slice(&(upserts.len() as u32).to_le_bytes());
    for (id, (row, src)) in upserts {
        buf.extend_from_slice(&id.to_le_bytes());
        buf.extend_from_slice(&row.flags.to_le_bytes());
        // Wire fit matches `SceneVideoMedia.fit`: 0 = default (contain),
        // 1 = fill, 2 = contain, 3 = cover, 4 = none, 5 = scale-down.
        buf.push(row.fit as u8);
        for value in [row.volume, row.rate, row.position] {
            buf.extend_from_slice(&value.to_le_bytes());
        }
        buf.extend_from_slice(&(src.len() as u32).to_le_bytes());
        buf.extend_from_slice(src.as_bytes());
    }
}

/// Decode an `EXVD` tail block starting at `slice[0..]` (for hostless tests and wire checks).
pub fn decode_video_tail(slice: &[u8]) -> Option<VideoTail> {
    if slice.len() < 13 {
        return None;
    }
    let mut r = exact_plan::bytes::Reader::new(slice);
    if r.u32().ok()? != VIDEO_TAIL_MAGIC {
        return None;
    }
    let whole = r.u8().ok()? != 0;
    let rem_count = r.u32().ok()? as usize;
    let mut removals = Vec::with_capacity(rem_count.min(1024));
    for _ in 0..rem_count {
        removals.push(r.u32().ok()?);
    }
    let upsert_count = r.u32().ok()? as usize;
    let mut upserts = Vec::with_capacity(upsert_count.min(1024));
    for _ in 0..upsert_count {
        let node = r.u32().ok()?;
        let flags = r.u32().ok()?;
        let fit = r.u8().ok()?;
        let mut value = || r.u32().ok().map(f32::from_bits);
        let playback = [value()?, value()?, value()?];
        let len = r.u32().ok()? as usize;
        let src = std::str::from_utf8(r.bytes(len).ok()?).ok()?.to_owned();
        upserts.push(VideoTailRow {
            node,
            flags,
            fit,
            playback,
            src,
        });
    }
    r.is_empty().then_some(VideoTail {
        whole,
        upserts,
        removals,
    })
}
