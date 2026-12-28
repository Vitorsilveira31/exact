//! Pixels drawn beside the frame, for a box that the frame shows turned, scaled or between two
//! pixels (LLP 1231 D2).
use super::{Frame, Grid, Rect};

impl Grid {
    /// This grid with twice, or half, as many pixels as often as a box at this scale needs, so
    /// that each pixel of the box covers more than half of one in the frame and at most one.
    pub(crate) fn denser(self, scale: [f64; 2]) -> Self {
        let times = scale.map(|n| n.abs().log2().ceil().clamp(-14., 4.) as i32);
        let side = |times: i32, layout: u32, pixels: u32| {
            let (more, by) = (times > 0, times.unsigned_abs());
            // Halves cancel, so nested boxes do not exhaust the numbers.
            let spare = layout.trailing_zeros().min(pixels.trailing_zeros());
            let (layout, pixels) = (layout >> spare, pixels >> spare);
            let grown = |n: u32| n << by.min(n.leading_zeros());
            if more {
                (layout, grown(pixels))
            } else {
                (grown(layout), pixels)
            }
        };
        let across = side(times[0], self.layout.0, self.pixels.0);
        let down = side(times[1], self.layout.1, self.pixels.1);
        Self {
            layout: (across.0, down.0),
            pixels: (across.1, down.1),
            origin: (0, 0),
        }
    }

    /// This grid for a frame that starts at another pixel of it.
    pub(crate) fn from_pixel(self, origin: (i32, i32)) -> Self {
        Self { origin, ..self }
    }

    /// The pixel that a frame on this grid starts at.
    pub(crate) fn origin(self) -> (i32, i32) {
        self.origin
    }
}

impl Frame {
    pub(crate) fn clear_of(size: Rect) -> Self {
        let mut frame = Self::new(0, 0, 0);
        (frame.width, frame.height) = (size.w as u32, size.h as u32);
        frame.pixels = vec![0; size.w as usize * size.h as usize];
        frame
    }

    /// The smallest rectangle around what is not clear.
    pub(crate) fn ink(&self) -> Option<Rect> {
        let width = self.width.max(1) as usize;
        let rows = || self.pixels.chunks(width);
        let shows = |row: &[u32]| row.iter().any(|&word| word != 0);
        let top = rows().position(shows)?;
        let bottom = rows().rposition(shows)? + 1;
        let (mut left, mut right) = (width, 0);
        for row in rows().take(bottom).skip(top) {
            left = row[..left].iter().position(|&n| n != 0).unwrap_or(left);
            let last = row[right..].iter().rposition(|&n| n != 0);
            right = last.map_or(right, |x| right + x + 1);
        }
        let [x, y, w, h] = [left, top, right - left, bottom - top].map(|n| n as i32);
        Some(Rect::new(x, y, w, h))
    }

    /// Fill `row` with the premultiplied words along a line. It starts at the point `from`, and
    /// each word is `step` further. A point between pixels blends them, and beyond the edges it
    /// is clear.
    pub(crate) fn along(&self, from: (f64, f64), step: (f64, f64), row: &mut [u32]) {
        // Whole pixels are in the high half. The next eight bits are a pixel's share.
        let fixed = |n: f64| (n * f64::from(1 << 16) * f64::from(1 << 16)) as i64;
        let start = |n: f64| fixed(n - 0.5) + (1 << 23);
        let (mut x, mut y) = (start(from.0), start(from.1));
        let step = (fixed(step.0), fixed(step.1));
        let (width, height) = (i64::from(self.width), i64::from(self.height));
        for word in row {
            let (left, top) = (x >> 32, y >> 32);
            let at = |x: i64, y: i64| {
                let inside = (0..width).contains(&x) && (0..height).contains(&y);
                inside.then(|| self.pixels[(y * width + x) as usize])
            };
            let near = (-1..width).contains(&left) && (-1..height).contains(&top);
            *word = if near {
                let tap = |dx, dy| at(left + dx, top + dy).unwrap_or(0);
                let (right, below) = ((x >> 24 & 255) as u32, (y >> 24 & 255) as u32);
                let upper = mix(tap(0, 0), tap(1, 0), right);
                mix(upper, mix(tap(0, 1), tap(1, 1), right), below)
            } else {
                0
            };
            (x, y) = (x + step.0, y + step.1);
        }
    }
}

/// `share` of 256 of `b` and the rest of `a`, for two channels at a time.
fn mix(a: u32, b: u32, share: u32) -> u32 {
    const PAIR: u32 = 0x00ff_00ff;
    let pair = |a: u32, b: u32| (a & PAIR) * (256 - share) + (b & PAIR) * share + 0x0080_0080;
    pair(a, b) >> 8 & PAIR | pair(a >> 8, b >> 8) & !PAIR
}
