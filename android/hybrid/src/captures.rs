//! The canvases that `captureScreenshot` writes to a file once this scene is applied, after the
//! moves of `fastSeek`.
use crate::{
    delta::{push_str, push_u32},
    Session,
};
use exact_core_engine::HostCommand::CaptureCanvas;

/// `"EXCP"` as a little-endian word, before the number of requests.
pub const CAPTURE_TAIL_MAGIC: u32 = 0x4558_4350;

impl Session {
    /// Append the node, the path, the flags and the `x`, `y`, `width` and `height` of a clip for
    /// each request, in the order of the action. Flag 1 says that there is a clip and flag 2 that
    /// the canvas has a `surface`.
    pub(crate) fn encode_captures(&mut self, buf: &mut Vec<u8>) {
        let mut rows = Vec::new();
        let mut count = 0;
        self.host_commands.retain(|command| {
            let CaptureCanvas(node, capture) = command else {
                return true;
            };
            count += 1;
            push_u32(&mut rows, *node);
            push_str(&mut rows, &capture.path);
            rows.push(u8::from(capture.clip.is_some()) | u8::from(capture.surface) << 1);
            for side in capture.clip.into_iter().flatten() {
                push_u32(&mut rows, side);
            }
            false
        });
        if count > 0 {
            push_u32(buf, CAPTURE_TAIL_MAGIC);
            push_u32(buf, count);
            buf.append(&mut rows);
        }
    }
}
