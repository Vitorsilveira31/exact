use crate::{Face, font};
use skrifa::{
    GlyphId, MetadataProvider,
    instance::Size,
    outline::{DrawSettings, OutlinePen, pen::PathStyle},
};

/// All that a glyph's coverage depends on.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct GlyphKey {
    pub face: Face,
    pub glyph: u16,
    /// The bits of the font size in CSS pixels, and of the device pixels in one.
    pub size: u32,
    pub scale: u32,
    /// Quarters of a device pixel that the glyph stands right of a whole one.
    pub quarter: u8,
}

/// The part of each device pixel that a glyph covers, in steps of 1/255. The mask's left and
/// top edges are in pixels from the glyph's origin on the baseline, down and to the right.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Mask {
    pub left: i32,
    pub top: i32,
    pub width: u32,
    pub height: u32,
    pub coverage: Vec<u8>,
}

pub type Point = [f64; 2];

/// Which parts of the plane an outline encloses, by how often it winds around them.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Rule {
    NonZero,
    EvenOdd,
}

/// A straight piece of an outline from its upper end to its lower one.
#[derive(Clone, Copy, Debug)]
pub struct Line {
    from: Point,
    to: Point,
    winding: i32,
}

impl Line {
    /// The piece between two points, y down. A level one encloses nothing.
    pub fn between(from: Point, to: Point) -> Option<Self> {
        if from[1] < to[1] {
            let winding = 1;
            Some(Self { from, to, winding })
        } else if from[1] > to[1] {
            let (from, to, winding) = (to, from, -1);
            Some(Self { from, to, winding })
        } else {
            None
        }
    }

    fn x(&self, y: f64) -> f64 {
        let part = (y - self.from[1]) / (self.to[1] - self.from[1]);
        self.from[0] + (self.to[0] - self.from[0]) * part
    }
}

/// Collects an outline as lines in device pixels, y down.
struct Lines {
    scale: f64,
    right: f64,
    start: Point,
    at: Point,
    out: Vec<Line>,
}

impl Lines {
    fn point(&self, x: f32, y: f32) -> Point {
        [
            f64::from(x) * self.scale + self.right,
            -f64::from(y) * self.scale,
        ]
    }

    fn line(&mut self, to: Point) {
        let from = std::mem::replace(&mut self.at, to);
        self.out.extend(Line::between(from, to));
    }
}

impl OutlinePen for Lines {
    fn move_to(&mut self, x: f32, y: f32) {
        self.at = self.point(x, y);
        self.start = self.at;
    }

    fn line_to(&mut self, x: f32, y: f32) {
        self.line(self.point(x, y));
    }

    /// Enough equal steps that no line is farther than 1/256 of a pixel from its curve, which
    /// is a quarter of the second difference over the square of the steps.
    fn quad_to(&mut self, cx: f32, cy: f32, x: f32, y: f32) {
        let (a, b, c) = (self.at, self.point(cx, cy), self.point(x, y));
        let bend = [0, 1].map(|i| a[i] - 2. * b[i] + c[i]);
        let bend = (bend[0] * bend[0] + bend[1] * bend[1]).sqrt();
        let steps = (bend * 64.).sqrt().ceil().max(1.);
        for step in 1..steps as u32 {
            let t = f64::from(step) / steps;
            let u = 1. - t;
            self.line([0, 1].map(|i| u * u * a[i] + 2. * u * t * b[i] + t * t * c[i]));
        }
        self.line(c);
    }

    fn curve_to(&mut self, _: f32, _: f32, _: f32, _: f32, _: f32, _: f32) {
        unreachable!("the bundled fonts' outlines are quadratic");
    }

    fn close(&mut self) {
        self.line(self.start);
    }
}

/// The coverage of a glyph, or `None` when it has no outline, as a space.
pub fn rasterize(key: &GlyphKey) -> Option<Mask> {
    fill(&lines(key)?, Rule::NonZero, ANYWHERE)
}

/// The leftmost and rightmost ink of a glyph between two heights, in pixels from its origin, down
/// and to the right. `None` when it has none there.
pub fn crossing(key: &GlyphKey, [top, bottom]: [f64; 2]) -> Option<[f64; 2]> {
    let lines = lines(key)?;
    let within = lines.iter().filter_map(|line| {
        let (from, to) = (line.from[1].max(top), line.to[1].min(bottom));
        (from < to).then(|| [line.x(from), line.x(to)])
    });
    let ends =
        |[left, right]: [f64; 2], [a, b]: [f64; 2]| [left.min(a).min(b), right.max(a).max(b)];
    let [left, right] = within.fold([f64::MAX, f64::MIN], ends);
    (left < right).then_some([left, right])
}

fn lines(key: &GlyphKey) -> Option<Vec<Line>> {
    let font = font(key.face.file());
    let size = f32::from_bits(key.size);
    let scale = f64::from(size) * f64::from(f32::from_bits(key.scale));
    let location = key.face.location(&font, size);
    let units = font.metrics(Size::unscaled(), &location).units_per_em;
    let mut lines = Lines {
        scale: scale / f64::from(units),
        right: f64::from(key.quarter) / 4.,
        start: [0.; 2],
        at: [0.; 2],
        out: vec![],
    };
    // This path style is the one that keeps the fractions of a varied outline.
    let settings =
        DrawSettings::unhinted(Size::unscaled(), &location).with_path_style(PathStyle::HarfBuzz);
    font.outline_glyphs()
        .get(GlyphId::from(key.glyph))?
        .draw(settings, &mut lines)
        .ok()?;
    Some(lines.out)
}

/// The exact area that closed outlines enclose in each pixel. Outlines may overlap, as those of
/// a variable font do: an area is what they enclose together and not the sum. The mask holds
/// what is within these whole left, top, right and bottom edges.
pub fn fill(lines: &[Line], rule: Rule, within: [f64; 4]) -> Option<Mask> {
    let ends = || lines.iter().flat_map(|line| [line.from, line.to]);
    let low = |i: usize| {
        let low = ends().map(|p| p[i]).fold(f64::INFINITY, f64::min);
        low.floor().max(within[i])
    };
    let high = |i: usize| {
        let high = ends().map(|p| p[i]).fold(f64::NEG_INFINITY, f64::max);
        high.ceil().min(within[i + 2])
    };
    let (left, top) = (low(0), low(1));
    // Not a number, or less than none, is no pixels.
    let (width, height) = ((high(0) - left) as usize, (high(1) - top) as usize);
    if width == 0 || height == 0 {
        return None;
    }
    let mut coverage = Vec::with_capacity(width * height);
    let mut coming = lines.to_vec();
    coming.sort_by(|a, b| a.from[1].total_cmp(&b.from[1]));
    let mut coming = coming.into_iter().peekable();
    let mut inside: Vec<Line> = vec![];
    for row in 0..height {
        let (from, to) = (top + row as f64, top + (row + 1) as f64);
        inside.extend(std::iter::from_fn(|| {
            coming.next_if(|line| line.from[1] < to)
        }));
        inside.retain(|line| line.to[1] > from);
        // Between these heights no line starts or ends.
        let mut cuts = vec![from, to];
        cuts.extend(
            inside
                .iter()
                .flat_map(|line| [line.from[1], line.to[1]])
                .filter(|y| (from..to).contains(y)),
        );
        cuts.sort_by(f64::total_cmp);
        cuts.dedup();
        let mut bands: Vec<_> = cuts.windows(2).map(|pair| (pair[0], pair[1])).collect();
        // What edges cover of the pixels they cross, and of every pixel from one on.
        let (mut area, mut onward) = (vec![0f64; width], vec![0f64; width + 1]);
        while let Some((from, to)) = bands.pop() {
            let mut across: Vec<_> = inside
                .iter()
                .filter(|line| line.from[1] <= from && line.to[1] >= to)
                .map(|line| (line.x(from), line.x(to), line.winding))
                .collect();
            // Between crossings the lines are in their order halfway down. At a crossing itself
            // rounding decides it.
            across.sort_by(|a, b| (a.0 + a.1).total_cmp(&(b.0 + b.1)));
            // Lines that cross are taken above and below the crossing.
            let crossing = across.windows(2).find_map(|pair| {
                let (above, below) = (pair[1].0 - pair[0].0, pair[1].1 - pair[0].1);
                let y = from + (to - from) * above / (above - below);
                (above.min(below) < -1e-9 && y > from && y < to).then_some(y)
            });
            if let Some(y) = crossing {
                bands.extend([(from, y), (y, to)]);
                continue;
            }
            let mut winding = 0;
            let is_inside = |winding: i32| match rule {
                Rule::NonZero => winding != 0,
                Rule::EvenOdd => winding % 2 != 0,
            };
            for (above, below, turn) in across {
                let before = winding;
                winding += turn;
                let sign = match (is_inside(before), is_inside(winding)) {
                    (false, true) => 1.,
                    (true, false) => -1.,
                    _ => continue,
                };
                let (near, far) = (above.min(below) - left, above.max(below) - left);
                let height = sign * (to - from);
                let past = (far.max(-1.) + 1.) as usize;
                for (x, area) in area.iter_mut().enumerate().take(past).skip(near as usize) {
                    *area += height * right_of(near, far, x as f64 + 1.);
                }
                onward[past.min(width)] += height;
            }
        }
        let mut all = 0.;
        coverage.extend(area.iter().zip(&onward).map(|(area, onward)| {
            all += onward;
            ((area + all) * 255. + 0.5) as u8
        }));
    }
    Some(Mask {
        left: left as i32,
        top: top as i32,
        width: width as u32,
        height: height as u32,
        coverage,
    })
}

/// Edges that hold every outline.
pub const ANYWHERE: [f64; 4] = [
    f64::NEG_INFINITY,
    f64::NEG_INFINITY,
    f64::INFINITY,
    f64::INFINITY,
];

/// The part of the pixel ending at `end` that is right of an edge running evenly from `near`
/// to `far`.
fn right_of(near: f64, far: f64, end: f64) -> f64 {
    // The integral of a value held between 0 and 1.
    let held = |x: f64| {
        if x <= 0. {
            0.
        } else if x < 1. {
            x * x / 2.
        } else {
            x - 0.5
        }
    };
    if far - near < 1e-9 {
        return (end - near).clamp(0., 1.);
    }
    (held(end - near) - held(end - far)) / (far - near)
}

#[cfg(test)]
#[path = "outline_tests.rs"]
mod tests;
