use crate::{Bytes, Letter, LetterKey, Shape};
use std::{borrow::Cow, collections::HashMap, ops::Range};

/// A decoded picture: rows of red, green, blue and alpha, not premultiplied.
#[derive(Clone, Debug, PartialEq)]
pub struct Picture {
    pub size: [u32; 2],
    pub pixels: Bytes,
}

impl Picture {
    /// A picture whose colours are multiplied by its alpha.
    pub fn from_premultiplied(size: [u32; 2], mut pixels: Bytes) -> Self {
        for [red, green, blue, alpha] in pixels.as_chunks_mut::<4>().0 {
            if !matches!(*alpha, 0 | 255) {
                let alpha = u32::from(*alpha);
                for channel in [red, green, blue] {
                    *channel = ((u32::from(*channel) * 255 + alpha / 2) / alpha).min(255) as u8;
                }
            }
        }
        Self { size, pixels }
    }
}

/// The pictures a host has, by the source that a page names. A page is drawn without a picture
/// that is not here, until the host adds it and lowers the page again. The host's fonts give
/// letters as pictures or outlines, and those are here too.
#[derive(Default)]
pub struct Pictures {
    sizes: HashMap<String, (u32, [u32; 2])>,
    next: u32,
    letters: HashMap<LetterKey, Letter>,
}

impl Pictures {
    /// Adds a picture of `size` pixels, in place of the source's last one. The host keeps the
    /// picture itself, decoded or not, by the number this gives, which a [`RasterKey`] names.
    ///
    /// # Panics
    /// When a side is zero.
    pub fn insert(&mut self, source: &str, size: [u32; 2]) -> u32 {
        assert!(size[0] > 0 && size[1] > 0, "{source}: an empty picture");
        let picture = self.next;
        self.next += 1;
        self.sizes.insert(source.into(), (picture, size));
        picture
    }

    /// The size of a source's picture.
    pub fn size(&self, source: &str) -> Option<[u32; 2]> {
        self.sizes.get(source).map(|(_, size)| *size)
    }

    /// Forgets a picture, and gives its number.
    pub fn remove(&mut self, source: &str) -> Option<u32> {
        self.sizes.remove(source).map(|(picture, _)| picture)
    }

    /// Adds what a glyph of one of the platform's fonts draws.
    pub fn letter(&mut self, key: LetterKey, letter: Letter) {
        self.letters.insert(key, letter);
    }

    /// Lets go of the letters, whose faces have other numbers now.
    pub fn forget_letters(&mut self) {
        self.letters.clear();
    }

    pub fn find_letter(&self, key: &LetterKey) -> Option<&Letter> {
        self.letters.get(key)
    }

    pub(crate) fn find(&self, source: &str) -> Option<(u32, [u32; 2])> {
        self.sizes.get(source).copied()
    }
}

/// How a picture fits its box (CSS Images 3 §5.5).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) enum Fit {
    Fill,
    Contain,
    Cover,
    None,
    ScaleDown,
}

/// A picture as one box shows it, resampled once to the device pixels that the box touches.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct RasterKey {
    /// The number that [`Pictures::insert`] gave it.
    pub picture: u32,
    pub size: [u32; 2],
    /// The box's and the whole picture's left, top, right and bottom edges from the raster's
    /// first pixel, in device pixels, as the bits of an `f32`.
    shape: [u32; 4],
    whole: [u32; 4],
}

impl RasterKey {
    pub(crate) fn pixels(&self) -> i64 {
        self.size.map(i64::from).iter().product()
    }

    /// A picture of `natural` size in points, in the middle of the box.
    pub(crate) fn new(
        picture: u32,
        natural: [u32; 2],
        fit: Fit,
        shape: &Shape,
        scale: f32,
    ) -> Self {
        let [left, top, right, bottom] = shape.edges;
        let start = [left.floor(), top.floor()];
        let edges = [
            left - start[0],
            top - start[1],
            right - start[0],
            bottom - start[1],
        ];
        let natural = natural.map(|side| side as f32);
        let ratio = [(right - left) / natural[0], (bottom - top) / natural[1]];
        let contain = ratio[0].min(ratio[1]);
        let by = match fit {
            Fit::Fill => ratio,
            Fit::Contain => [contain; 2],
            Fit::Cover => [ratio[0].max(ratio[1]); 2],
            Fit::None => [scale; 2],
            Fit::ScaleDown => [contain.min(scale); 2],
        };
        // A side that the picture fills has the box's own edges.
        let whole = std::array::from_fn(|i| {
            let (from, to) = (edges[i % 2], edges[i % 2 + 2]);
            let spare = to - from - natural[i % 2] * by[i % 2];
            match (by[i % 2] == ratio[i % 2], i < 2) {
                (true, _) => edges[i],
                (false, true) => from + spare / 2.,
                (false, false) => to - spare / 2.,
            }
        });
        Self {
            picture,
            size: [edges[2].ceil() as u32, edges[3].ceil() as u32],
            shape: edges.map(f32::to_bits),
            whole: whole.map(f32::to_bits),
        }
    }

    /// Rows of red, green, blue and alpha, premultiplied, clear where the picture does not
    /// reach. Each pixel is a mean of the picture, weighted by a triangle that reaches one
    /// pixel of the picture or of the raster to each side, whichever is wider. The weights are
    /// whole parts of [`ONE`], so every machine gives the same bytes.
    ///
    /// # Panics
    /// When `picture` does not have four bytes for each pixel.
    pub fn resample(&self, picture: &Picture) -> Bytes {
        let area = picture.size.map(|side| side as usize);
        assert_eq!(picture.pixels.len(), area[0] * area[1] * 4);
        let [across, down] = [0, 1].map(|axis| {
            let side = |edges: &[u32; 4]| [axis, axis + 2].map(|i| f32::from_bits(edges[i]));
            let sides = (side(&self.shape), side(&self.whole));
            weights(self.size[axis], sides, picture.size[axis])
        });
        let pixels = picture.pixels.as_chunks::<4>().0;
        let least = |row: &[[u8; 4]]| row.iter().fold(255, |least, pixel| pixel[3].min(least));
        if pixels.chunks(area[0]).all(|row| least(row) == 255) {
            let lines = |lines: Range<usize>| {
                let bytes = lines.start * area[0] * 4..lines.end * area[0] * 4;
                Cow::Borrowed(&picture.pixels[bytes])
            };
            return mean::<_, { SHIFT - 8 }>(lines, area[0], &across, &down);
        }
        let multiplied = |lines: Range<usize>| -> Cow<[u16]> {
            let lines = &pixels[lines.start * area[0]..lines.end * area[0]];
            let parts = lines.iter().flat_map(|&[red, green, blue, alpha]| {
                let part = |c: u8| (u32::from(c) * u32::from(alpha) * 256 + 127) / 255;
                [red, green, blue, 255].map(|c| part(c) as u16)
            });
            parts.collect()
        };
        mean::<_, SHIFT>(multiplied, area[0], &across, &down)
    }
}

/// The whole of a mean.
const ONE: u32 = 1 << SHIFT;
const SHIFT: u32 = 14;

/// How many rows are weighted across at a time. A processor adds to several sums at once.
const ROWS: usize = 16;

/// The weighted means of a picture `width` pixels wide, down and then across. `lines` gives rows of
/// it. A sum down, shifted right by `BY`, is 256 times a channel of the result.
fn mean<'a, T: Copy + Into<u32> + 'a, const BY: u32>(
    lines: impl Fn(Range<usize>) -> Cow<'a, [T]>,
    width: usize,
    across: &[Weights],
    down: &[Weights],
) -> Bytes
where
    [T]: ToOwned<Owned = Vec<T>>,
{
    let shown = across.iter().filter(|column| !column.parts.is_empty());
    let first = shown.clone().map(|column| column.first).min().unwrap_or(0);
    let end = shown.map(|column| column.first + column.parts.len()).max();
    let end = end.unwrap_or(first);
    let mut sums = vec![[0u32; 4]; end - first];
    let mut weighed = vec![[[0u16; 4]; ROWS]; end - first];
    let mut out = Bytes::zeros(across.len() * down.len() * 4);
    let pixels = out.as_chunks_mut::<4>().0;
    for (rows, out) in down
        .chunks(ROWS)
        .zip(pixels.chunks_mut(across.len() * ROWS))
    {
        let used = rows.iter().filter(|row| !row.parts.is_empty());
        let top = used.clone().map(|row| row.first).min().unwrap_or(0);
        let bottom = used.map(|row| row.first + row.parts.len()).max();
        let picture = lines(top..bottom.unwrap_or(top));
        for (at, row) in rows.iter().enumerate() {
            sums.fill([1 << (BY - 1); 4]);
            for (line, part) in (row.first..).zip(&row.parts) {
                let line = (line - top) * width;
                let from = &picture[(line + first) * 4..(line + end) * 4];
                for (sum, value) in sums.as_flattened_mut().iter_mut().zip(from) {
                    *sum += u32::from(*part) * (*value).into();
                }
            }
            for (pixel, sum) in weighed.iter_mut().zip(&sums) {
                pixel[at] = sum.map(|sum| (sum >> BY) as u16);
            }
        }
        for (x, column) in across.iter().enumerate() {
            let mut sums = [[1 << (SHIFT + 7); 4]; ROWS];
            let from = &weighed[column.first.saturating_sub(first)..];
            for (part, pixels) in column.parts.iter().zip(from) {
                for (sum, value) in sums
                    .as_flattened_mut()
                    .iter_mut()
                    .zip(pixels.as_flattened())
                {
                    *sum += u32::from(*part) * u32::from(*value);
                }
            }
            for (row, sum) in out.chunks_exact_mut(across.len()).zip(sums) {
                row[x] = sum.map(|sum: u32| (sum >> (SHIFT + 8)) as u8);
            }
        }
    }
    out
}

/// What a pixel of a raster shows along one axis: a part of each picture pixel from `first`.
struct Weights {
    first: usize,
    parts: Vec<u16>,
}

/// The weights of `count` raster pixels, where a box and the whole picture, of `pixels`
/// pixels, have these start and end edges. They sum to how much of the box's part of the
/// raster pixel the picture reaches, in parts of [`ONE`]. The box's own coverage is the renderer's to apply.
fn weights(count: u32, (shape, whole): ([f32; 2], [f32; 2]), pixels: u32) -> Vec<Weights> {
    let step = pixels as f32 / (whole[1] - whole[0]);
    let reach = step.max(1.);
    let weight = |at: u32| {
        let from = (at as f32).max(shape[0]);
        let to = (at as f32 + 1.).min(shape[1]);
        let shown = (to.min(whole[1]) - from.max(whole[0])) / (to - from);
        if shown.is_nan() || shown <= 0. {
            return Weights {
                first: 0,
                parts: vec![],
            };
        }
        let centre = (at as f32 + 0.5 - whole[0]) * step;
        let first = ((centre - reach).floor().max(0.) as u32).min(pixels - 1);
        let end = ((centre + reach).ceil().max(0.) as u32).clamp(first + 1, pixels);
        let near = |pixel: u32| (reach - (pixel as f32 + 0.5 - centre).abs()).max(0.);
        let sum: f32 = (first..end).map(near).sum();
        // Each part ends at the rounded sum of those before it and itself, so that together they
        // are all that is shown.
        let (mut before, mut given) = (0., 0);
        let parts = (first..end).map(|pixel| {
            before += near(pixel);
            let part = match sum > 0. {
                true => before / sum,
                // Past the picture's edge, its nearest pixel.
                false => 1.,
            };
            let to = (part * shown * ONE as f32 + 0.5) as u16;
            to - std::mem::replace(&mut given, to)
        });
        let parts = parts.collect();
        Weights {
            first: first as usize,
            parts,
        }
    };
    (0..count).map(weight).collect()
}
