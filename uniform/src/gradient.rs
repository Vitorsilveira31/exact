use crate::Shape;
use exact_uniform_text::Mask;
use std::sync::Arc;

/// The most entries of a ramp: the shortest side of the atlas.
const LONGEST: u32 = 1024;
/// The most entries to a device pixel, so that a step of one pixel is a whole `f32`.
const FINEST: u32 = 63;

/// The colours along a gradient's line, at the middles of equal parts of it.
#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub struct Ramp {
    /// Where each stop is, as the bits of an `f32`, and its red, green, blue and alpha.
    stops: Vec<(u32, [u8; 4])>,
    pub length: u32,
}

/// A box whose colour changes along a line. A device adds and multiplies whole numbers to find
/// a pixel's entry, so none rounds its own way (LLP 1172.023.007 D3).
#[derive(Clone, Debug, PartialEq)]
pub struct Gradient {
    pub ramp: Arc<Ramp>,
    pub shape: Shape,
    /// The pixel `x` to the right of the one that holds the top left corner and `y` below it
    /// takes the entry `line[2] + (line[0] * x + line[1] * y + line[3]) / 65536`, or the end
    /// that is nearest.
    pub line: [i32; 4],
    /// The index of its group in the page.
    pub group: u32,
}

impl Ramp {
    /// Red, green, blue and alpha of each entry, one row for each, multiplied by the alpha as
    /// CSS interpolates them (CSS Images 3 §3.4.2).
    pub fn mask(&self) -> Mask {
        let stop = |(at, [red, green, blue, alpha]): (u32, [u8; 4])| {
            let part = f64::from(alpha) / 255.;
            let colour = [red, green, blue].map(|channel| f64::from(channel) * part);
            let [red, green, blue] = colour;
            (
                f64::from(f32::from_bits(at)),
                [red, green, blue, f64::from(alpha)],
            )
        };
        let stops: Vec<_> = self.stops.iter().copied().map(stop).collect();
        let entry = |nth: u32| {
            let at = (f64::from(nth) + 0.5) / f64::from(self.length);
            let next = stops.partition_point(|(stop, _)| *stop <= at);
            match (next.checked_sub(1).map(|last| stops[last]), stops.get(next)) {
                (Some((start, from)), Some((end, to))) => {
                    let part = (at - start) / (end - start);
                    std::array::from_fn(|i| from[i] + (to[i] - from[i]) * part)
                }
                (Some((_, colour)), None) => colour,
                (None, next) => next.map_or([0.; 4], |(_, colour)| *colour),
            }
        };
        let entries: Vec<[f64; 4]> = (0..self.length).map(entry).collect();
        let rows = (0..4).flat_map(|row| entries.iter().map(move |entry| entry[row]));
        Mask {
            left: 0,
            top: 0,
            width: self.length,
            height: 4,
            coverage: rows.map(|value| (value + 0.5) as u8).collect(),
        }
    }
}

impl Gradient {
    /// `line` is where the gradient starts and ends in parts of the box.
    pub(crate) fn new(shape: Shape, line: [f32; 4], stops: &[(f32, u32)], group: u32) -> Self {
        let [left, top, right, bottom] = shape.edges.map(f64::from);
        let size = [right - left, bottom - top];
        let end = |i: usize| f64::from(line[i]) * size[i % 2];
        let [x, y] = [end(2) - end(0), end(3) - end(1)];
        // A line shorter than a pixel has no colour between its ends to show.
        let long = x.hypot(y).max(1.);
        let pixels = (long.ceil() as u32).min(LONGEST);
        // An odd number of entries to a pixel has one in its middle.
        let fine = (LONGEST / pixels).min(FINEST);
        let length = pixels * (fine - (1 - fine % 2));
        let step = [x, y].map(|by| by / long / long * f64::from(length));
        let first = [left.fract() + end(0), top.fract() + end(1)];
        let start = (0.5 - first[0]) * step[0] + (0.5 - first[1]) * step[1];
        let fixed = |entries: f64| (entries * 65536.).round() as i32;
        Self {
            ramp: Arc::new(Ramp {
                stops: stops
                    .iter()
                    .map(|(at, colour)| (at.to_bits(), colour.to_be_bytes()))
                    .collect(),
                length,
            }),
            shape,
            line: [
                fixed(step[0]),
                fixed(step[1]),
                start.floor() as i32,
                fixed(start - start.floor()),
            ],
            group,
        }
    }

    /// The entry of a pixel, from the one that holds the top left corner.
    pub fn entry(&self, x: i32, y: i32) -> u32 {
        let [right, down, whole, part] = self.line;
        let entry = ((right * x + down * y + part) >> 16) + whole;
        entry.clamp(0, self.ramp.length as i32 - 1) as u32
    }
}
