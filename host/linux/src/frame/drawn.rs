//! What was drawn on a frame. A later frame in the same memory restores only that.
use super::Rect;

/// The height of a tile in pixels. A line of tiles is one word, so 64 of them span the frame.
const TILE: usize = 16;

/// The tiles of a frame that may no longer show its ground. The default one records nothing.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Drawn {
    width: usize,
    tiles: Vec<u64>,
}

impl Drawn {
    /// Record what is drawn on a frame of this size, which shows only its ground now.
    pub fn new(width: u32, height: u32) -> Self {
        Self {
            width: width as usize,
            tiles: vec![0; (height as usize).div_ceil(TILE)],
        }
    }

    /// `area` is inside the frame.
    pub(super) fn mark(&mut self, area: Rect) {
        if area.is_empty() || self.tiles.is_empty() {
            return;
        }
        let across = self.width.div_ceil(64);
        let tile = |x: i32| x as usize / across;
        let (first, last) = (tile(area.x), tile(area.x + area.w - 1));
        let word = (u64::MAX << first) & (u64::MAX >> (63 - last));
        let lines = area.y as usize / TILE..=(area.y + area.h - 1) as usize / TILE;
        for line in &mut self.tiles[lines] {
            *line |= word;
        }
    }

    /// Give the drawn tiles their ground again. Return how many pixels that took.
    pub fn restore(&self, pixels: &mut [u32], ground: u32) -> usize {
        let across = self.width.div_ceil(64);
        let mut count = 0;
        for (lines, &word) in pixels.chunks_mut(self.width * TILE).zip(&self.tiles) {
            let (mut rest, mut from) = (word, 0);
            while rest != 0 {
                let skip = rest.trailing_zeros();
                let run = (rest >> skip).trailing_ones();
                from += skip as usize;
                let to = from + run as usize;
                let columns = from * across..(to * across).min(self.width);
                if columns.len() == self.width {
                    lines.fill(ground);
                } else {
                    for line in lines.chunks_mut(self.width) {
                        line[columns.clone()].fill(ground);
                    }
                }
                count += columns.len() * (lines.len() / self.width);
                rest = rest.checked_shr(skip + run).unwrap_or(0);
                from = to;
            }
        }
        count
    }
}
