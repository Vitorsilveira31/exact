//! The ground of a frame, in the memory of an earlier frame. That memory still shows the ground
//! wherever the earlier frame drew nothing.
use display::{frame::Drawn, Frame};

/// The least pixels of a frame that gains from this (LLP 1271.007 D3).
pub(crate) const LEAST: usize = if cfg!(test) { 0 } else { 4 << 20 };

/// The memory of one frame, and what was drawn there.
struct Used {
    memory: *const u32,
    size: (u32, u32),
    ground: u32,
    drawn: Drawn,
}

#[derive(Default)]
pub(crate) struct Ground {
    spare: Option<Vec<u32>>,
    /// The frame that `spare` belonged to, then the presented one, then the new one.
    old: Option<Used>,
    shown: Option<Used>,
    new: Option<Used>,
    /// How many pixels the last frame gave their ground.
    #[cfg(test)]
    pub filled: usize,
}

impl Ground {
    /// Start a frame, in the memory that [`Ground::presented`] retired. Without memory, the
    /// frame fills its own.
    pub fn begin(&mut self, spare: Option<Vec<u32>>) {
        self.spare = spare;
        self.new = None;
    }

    /// Give a frame of one colour its pixels, and let it record what is drawn on them.
    pub fn fill(&mut self, frame: &mut Frame) {
        let (&[ground], Some(mut pixels)) = (&frame.pixels[..], self.spare.take()) else {
            return;
        };
        let size = (frame.width, frame.height);
        let count = size.0 as usize * size.1 as usize;
        let old = self.old.take().filter(|old| {
            pixels.len() == count
                && (old.memory, old.size, old.ground) == (pixels.as_ptr(), size, ground)
        });
        let _filled = match old {
            Some(old) => old.drawn.restore(&mut pixels, ground),
            None => {
                pixels.clear();
                pixels.resize(count, ground);
                count
            }
        };
        debug_assert!(pixels.iter().all(|&pixel| pixel == ground));
        #[cfg(test)]
        {
            self.filled = _filled;
        }
        self.new = Some(Used {
            memory: pixels.as_ptr(),
            size,
            ground,
            drawn: Drawn::default(),
        });
        frame.pixels = pixels;
        frame.drawn = Drawn::new(size.0, size.1);
    }

    /// Nothing draws on the new frame from now on.
    pub fn end(&mut self, frame: &mut Frame) {
        if let Some(new) = &mut self.new {
            new.drawn = std::mem::take(&mut frame.drawn);
        }
    }

    /// The new frame is on the display, and the memory of the one that it replaces is spare.
    pub fn presented(&mut self) {
        self.old = std::mem::replace(&mut self.shown, self.new.take());
    }
}
