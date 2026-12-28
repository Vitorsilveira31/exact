//! The small window that shows a video above other apps.
use crate::Session;
use exact_core_engine::HostCommand::FloatVideo;

/// `"EXPP"` as a little-endian word, before the node of the video. Node 0 closes the window.
pub const PICTURE_TAIL_MAGIC: u32 = 0x4558_5050;

impl Session {
    /// The window shows one video, so the last command of an action wins.
    pub(crate) fn encode_picture(&mut self, buf: &mut Vec<u8>) {
        let mut last = None;
        self.host_commands.retain(|command| {
            let FloatVideo(node) = command else {
                return true;
            };
            last = Some(node.unwrap_or(0));
            false
        });
        if let Some(node) = last {
            buf.extend(PICTURE_TAIL_MAGIC.to_le_bytes());
            buf.extend(node.to_le_bytes());
        }
    }

    /// Make `pictureInPictureEnabled` false on a device without the feature.
    pub fn picture_unavailable(&mut self) {
        self.engine
            .update_host_facts(|facts| facts.floats_video = false);
    }
}
