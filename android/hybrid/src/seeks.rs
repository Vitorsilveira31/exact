//! The players that `fastSeek` moves with this scene, after its video and audio rows.
use crate::Session;
use exact_core_engine::HostCommand::SeekMedia;

/// `"EXSK"` as a little-endian word, before the number of moves.
pub const SEEK_TAIL_MAGIC: u32 = 0x4558_534B;

impl Session {
    /// Append `[node, milliseconds]` for each move, in the order of the action.
    pub(crate) fn encode_seeks(&mut self, buf: &mut Vec<u8>) {
        let mut moves = Vec::new();
        self.host_commands.retain(|command| {
            let SeekMedia(node, seconds) = command else {
                return true;
            };
            // A time before the start goes to the start, and the cast stops at the last `Int`.
            let ms = (f64::from_bits(*seconds) * 1000.0).round().max(0.0) as i32;
            moves.push([*node, ms as u32]);
            false
        });
        if !moves.is_empty() {
            let head = [SEEK_TAIL_MAGIC, moves.len() as u32];
            for word in head.into_iter().chain(moves.into_iter().flatten()) {
                buf.extend(word.to_le_bytes());
            }
        }
    }
}
