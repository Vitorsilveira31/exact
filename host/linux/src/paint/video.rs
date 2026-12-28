//! A native video occupies the same box as a picture. Record it even before
//! the first picture arrives, when the decoder only knows its source.
use super::{Clip, Radii, Rect};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct VideoBox {
    pub node: u32,
    pub rect: Rect,
    pub clip: Clip,
    pub radii: Radii,
    pub alpha: u32,
    pub fit: u32,
    pub covered: bool,
}

impl VideoBox {
    pub(super) fn cover(&mut self, drawn: Rect) {
        self.covered |= !self.clip.rect.intersect(drawn).is_empty();
    }

    /// The window draws a focus ring just inside `rect`. Leave it free where the box holds
    /// the video.
    pub(super) fn focus(&mut self, rect: Rect) {
        let port = self.clip.rect;
        if port.intersect(rect) == port {
            self.clip.rect = port.intersect(rect.inset([3; 4]));
        } else {
            self.cover(rect);
        }
    }

    pub fn destination(self, (w, h): (u32, u32)) -> Rect {
        super::destination(self.rect, self.fit, w.into(), h.into())
    }
}
