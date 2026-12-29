//! A subtree that is turned, scaled or moved by part of a pixel. It is drawn upright into a clear
//! layer of its own, which is then sampled where the frame shows it.
use super::{Clip, Frame, Inherited, Native, Painted, Rect, Target};
use crate::frame::Grid;

/// The least part of its size that a box still shows at. A box has at most this many pixels.
const LEAST: f64 = 1. / 16384.;
/// The most pixels of a layer. Boxes turned inside each other can ask for more.
const MOST: i64 = 1 << 26;
/// The most pixels of a layer for one of the layout. Larger letters fail to draw.
const DENSEST: f32 = 32.;
/// Keep the numbers of a rectangle far from the end of their type.
const FAR: f64 = (1 << 28) as f64;

/// How a box is drawn away from its layout: moved, then turned and scaled about its middle.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Pose {
    /// In layout pixels.
    pub shift: [f64; 2],
    pub degrees: f64,
    pub scale: [f64; 2],
}

/// `x` and `y` of a point become `a·x + c·y + e` and `b·x + d·y + f`, as for a CSS `matrix()`.
#[derive(Clone, Copy, Debug, PartialEq)]
struct Matrix([f64; 6]);

impl Matrix {
    fn new(pose: Pose, [x, y]: [f64; 2]) -> Self {
        // A quarter turn keeps edges exact, which the sine of its radians does not.
        let (sin, cos) = match pose.degrees.rem_euclid(360.) {
            0. => (0., 1.),
            90. => (1., 0.),
            180. => (0., -1.),
            270. => (-1., 0.),
            turn => turn.to_radians().sin_cos(),
        };
        let ([across, down], [dx, dy]) = (pose.scale, pose.shift);
        let [a, b, c, d] = [cos * across, sin * across, -sin * down, cos * down];
        let (e, f) = (x + dx - a * x - c * y, y + dy - b * x - d * y);
        Self([a, b, c, d, e, f])
    }

    fn at(self, x: f64, y: f64) -> (f64, f64) {
        let [a, b, c, d, e, f] = self.0;
        (a * x + c * y + e, b * x + d * y + f)
    }

    /// Nothing for a matrix that leaves no area.
    fn inverse(self) -> Option<Self> {
        let [a, b, c, d, e, f] = self.0;
        let area = a * d - b * c;
        let [a, b, c, d] = [d / area, -b / area, -c / area, a / area];
        let inverse = [a, b, c, d, -a * e - c * f, -b * e - d * f];
        let finite = inverse.iter().all(|n| n.is_finite());
        finite.then_some(Self(inverse))
    }

    /// This matrix after `first`.
    fn after(self, first: Self) -> Self {
        let [a, b, c, d, e, f] = first.0;
        let [ax, bx] = [self.at(a, b), self.at(c, d)];
        let ([_, _, _, _, x, y], moved) = (self.0, self.at(e, f));
        Self([ax.0 - x, ax.1 - y, bx.0 - x, bx.1 - y, moved.0, moved.1])
    }

    /// From layout pixels to a grid's pixels.
    fn pixels(grid: Grid) -> Self {
        let ((across, down), (left, top)) = (grid.scale(), grid.origin());
        let [e, f] = [left, top].map(|n| -f64::from(n));
        Self([across.into(), 0., 0., down.into(), e, f])
    }

    /// The smallest whole rectangle around where `r` goes.
    fn around(self, r: Rect) -> Rect {
        let [x, y, w, h] = [r.x, r.y, r.w, r.h].map(f64::from);
        let corners = [(x, y), (x + w, y), (x, y + h), (x + w, y + h)];
        let corners = corners.map(|(x, y)| self.at(x, y));
        let side = |pick: fn(&(f64, f64)) -> f64| {
            let sides = corners.iter().map(pick);
            // A turn can leave a whole edge just beyond itself.
            let low = sides.clone().fold(f64::MAX, f64::min) + 1e-6;
            let high = sides.fold(f64::MIN, f64::max) - 1e-6;
            let whole = |n: f64| n.clamp(-FAR, FAR) as i32;
            (whole(low.floor()), whole(high.ceil()))
        };
        let ((x, right), (y, bottom)) = (side(|p| p.0), side(|p| p.1));
        Rect::new(x, y, (right - x).max(0), (bottom - y).max(0))
    }
}

/// Where a target in a posed box takes the pointer.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Upright {
    /// From the frame to where the posed box was drawn upright.
    back: Matrix,
    /// The whole target, and the part of it that its clips let through.
    whole: Rect,
    part: Rect,
}

impl Upright {
    pub(super) fn contains(&self, x: i32, y: i32) -> bool {
        let (x, y) = self.back.at(f64::from(x) + 0.5, f64::from(y) + 0.5);
        self.part.contains(x.floor() as i32, y.floor() as i32)
    }

    pub(super) fn offset(&self, x: f32, y: f32) -> [f32; 2] {
        let (x, y) = self.back.at(x.into(), y.into());
        [
            (x - f64::from(self.whole.x)) as f32,
            (y - f64::from(self.whole.y)) as f32,
        ]
    }
}

/// What a posed box interrupts: the frame around it, and where its own targets start.
pub(super) struct Layer {
    around: Frame,
    grid: Grid,
    clip: Clip,
    /// From where the box is upright to where it shows, in layout pixels.
    turned: Matrix,
    /// The other way, in layout pixels and from the frame's pixels to the layer's. Nothing for
    /// a box that does not show.
    back: Option<(Matrix, Matrix)>,
    controls: usize,
    scrollers: usize,
    posed: usize,
    #[cfg(feature = "toggles")]
    labels: usize,
    #[cfg(feature = "pointing")]
    hovers: usize,
    #[cfg(feature = "pointer-events")]
    pointers: usize,
    #[cfg(feature = "places")]
    places: usize,
    /// What lies under the box. The box covers it where it shows, and not where it is upright.
    #[cfg(feature = "native-fields")]
    covers: Option<super::fields::Covers>,
    #[cfg(feature = "pages")]
    pages: Vec<super::PageBox>,
}

/// Draw what follows into a layer, until [`close`].
pub(super) fn open(
    pose: Pose,
    node: &exact_scene::Node,
    from: &mut Inherited,
    out: &mut Painted,
    native: &mut impl Native,
) -> Layer {
    let (x, y) = (from.origin.0 + node.x, from.origin.1 + node.y);
    let middle = [x + node.width / 2., y + node.height / 2.].map(f64::from);
    let turned = Matrix::new(pose, middle);
    let outer = native.grid();
    let shown = outer.clip(from.clip).rect.intersect(out.frame.bounds());
    let mut grid = outer;
    let mut part = Rect::default();
    let back = turned.inverse().zip(Matrix::pixels(outer).inverse());
    let back = back.filter(|_| !shown.is_empty() && pose.scale.iter().all(|n| n.abs() >= LEAST));
    let back = back.and_then(|(upright, pixels)| {
        let from = upright.after(pixels);
        let mut fine = pose.scale;
        loop {
            let next = outer.denser(fine);
            // The blend at the edges reads one pixel further.
            let room = Matrix::pixels(next).after(from).around(shown);
            let room = room.inset([-2; 4]);
            let (now, before) = (next.scale(), outer.scale());
            let sharp = now.0.max(now.1) > DENSEST.max(before.0).max(before.1);
            if !sharp && i64::from(room.w) * i64::from(room.h) <= MOST {
                (grid, part) = (next.from_pixel((room.x, room.y)), room);
                return Some((upright, Matrix::pixels(grid).after(from)));
            }
            // No grid is coarser than at the least scale.
            if fine.iter().all(|n| n.abs() <= LEAST) {
                return None;
            }
            fine = fine.map(|n| n / 2.);
        }
    });
    let whole = Rect::new(0, 0, part.w, part.h);
    let seen = Matrix::pixels(grid).inverse().filter(|_| back.is_some());
    let layer = Layer {
        around: std::mem::replace(&mut out.frame, Frame::clear_of(whole)),
        grid: outer,
        clip: from.clip,
        turned,
        back,
        controls: out.controls.len(),
        scrollers: out.scrollers.len(),
        posed: out.posed.len(),
        #[cfg(feature = "toggles")]
        labels: out.labels.len(),
        #[cfg(feature = "pointing")]
        hovers: out.hovers.len(),
        #[cfg(feature = "pointer-events")]
        pointers: out.pointers.len(),
        #[cfg(feature = "places")]
        places: out.places.len(),
        #[cfg(feature = "native-fields")]
        covers: out.covers.take(),
        #[cfg(feature = "pages")]
        pages: std::mem::take(&mut out.pages),
    };
    native.set_grid(grid);
    from.clip = Clip::to(seen.map_or(whole, |seen| seen.around(whole)));
    layer
}

/// Blend the layer into the frame around it, and move its targets to where they show.
pub(super) fn close(layer: Layer, out: &mut Painted, native: &mut impl Native) {
    let drawn = std::mem::replace(&mut out.frame, layer.around);
    native.set_grid(layer.grid);
    let port = |r: Rect| match layer.back {
        Some(_) => layer.turned.around(r).intersect(layer.clip.rect),
        None => Rect::default(),
    };
    if let Some((back, _)) = layer.back {
        for (_, inner) in &mut out.posed[layer.posed..] {
            inner.back = inner.back.after(back);
        }
        let controls = out.controls.iter().enumerate().skip(layer.controls);
        let controls = controls.map(|(at, c)| (Target::Control(at), c.rect, c.clip));
        let ports = out.scrollers.iter().enumerate().skip(layer.scrollers);
        let ports = ports.map(|(at, s)| (Target::Scroller(at), s.port, s.port));
        let targets = controls.chain(ports);
        #[cfg(feature = "pointer-events")]
        let targets = targets.chain(
            (out.pointers.iter().enumerate().skip(layer.pointers))
                .map(|(at, (p, _))| (Target::Pointer(at), p.rect, p.clip)),
        );
        out.posed.extend(targets.map(|(target, whole, clip)| {
            let part = whole.intersect(clip);
            (target, Upright { back, whole, part })
        }));
    }
    let boxes = out.controls[layer.controls..].iter_mut();
    #[cfg(feature = "toggles")]
    let boxes = boxes.chain(&mut out.labels[layer.labels..]);
    #[cfg(feature = "pointing")]
    let boxes = boxes.chain(&mut out.hovers[layer.hovers..]);
    #[cfg(feature = "pointer-events")]
    let boxes = boxes.chain((out.pointers[layer.pointers..].iter_mut()).map(|(p, _)| p));
    #[cfg(feature = "places")]
    let boxes = boxes.chain(&mut out.places[layer.places..]);
    for target in boxes {
        target.rect = layer.turned.around(target.rect);
        target.clip = port(target.clip);
    }
    for scroller in &mut out.scrollers[layer.scrollers..] {
        scroller.port = port(scroller.port);
    }
    #[cfg(feature = "native-fields")]
    {
        out.covers = layer.covers;
    }
    #[cfg(feature = "pages")]
    {
        out.pages = layer.pages;
    }
    let Some((_, back)) = layer.back else {
        return;
    };
    let Some((ink, ahead)) = drawn.ink().zip(back.inverse()) else {
        return;
    };
    let clip = layer.grid.clip(layer.clip);
    let shown = ahead.around(ink.inset([-1; 4]));
    let shown = shown.intersect(clip.rect).intersect(out.frame.bounds());
    if shown.is_empty() {
        return;
    }
    #[cfg(feature = "native-fields")]
    if let Some(layout) = Matrix::pixels(layer.grid).inverse() {
        let drawn = layout.around(shown);
        if let Some(covers) = &mut out.covers {
            covers.add(drawn);
        }
        #[cfg(feature = "pages")]
        super::pages::cover(&mut out.pages, drawn);
    }
    let mut words = vec![0; shown.w as usize * shown.h as usize];
    let [a, b, ..] = back.0;
    for (row, y) in words.chunks_mut(shown.w as usize).zip(shown.y..) {
        let from = back.at(f64::from(shown.x) + 0.5, f64::from(y) + 0.5);
        drawn.along(from, (a, b), row);
    }
    out.frame.over(shown, &words, clip);
}
