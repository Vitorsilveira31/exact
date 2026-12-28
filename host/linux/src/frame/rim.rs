//! How much of each pixel a rounded shape holds, for frames laid over another picture.

use super::{Radii, Rect};

const LINES: usize = 16;

/// The part of one row inside every shape: where it begins and ends on each of its lines.
pub(super) struct Rim([(f64, f64); LINES]);

impl Rim {
    /// `shapes` holds each rectangle with its fitted radii.
    pub(super) fn new(shapes: &[(Rect, Radii)], y: i32) -> Self {
        Self(std::array::from_fn(|line| {
            let y = f64::from(y) + (line as f64 + 0.5) / LINES as f64;
            let mut part = (f64::MIN, f64::MAX);
            for &(rect, [tl, tr, br, bl]) in shapes {
                let above = y - f64::from(rect.y);
                let below = f64::from(rect.h) - above;
                let left = cut(tl, above).max(cut(bl, below));
                let right = cut(tr, above).max(cut(br, below));
                part.0 = part.0.max(f64::from(rect.x) + left);
                part.1 = part.1.min(f64::from(rect.x + rect.w) - right);
            }
            part
        }))
    }

    /// The columns that the shapes touch.
    pub(super) fn touched(&self) -> (i32, i32) {
        let filled = self.0.iter().filter(|(from, to)| from < to);
        let (from, to) = filled.fold((f64::MAX, f64::MIN), |all, part| {
            (all.0.min(part.0), all.1.max(part.1))
        });
        if from < to {
            (from.floor() as i32, to.ceil() as i32)
        } else {
            (0, 0)
        }
    }

    /// The columns that the shapes fill. The end is before the start where they fill none.
    pub(super) fn filled(&self) -> (i32, i32) {
        let (from, to) = self.0.iter().fold((f64::MIN, f64::MAX), |all, part| {
            (all.0.max(part.0), all.1.min(part.1))
        });
        (from.ceil() as i32, to.floor() as i32)
    }

    /// How much of the pixel in column `x` is inside, of 255.
    pub(super) fn share(&self, x: i32) -> u32 {
        let (left, right) = (f64::from(x), f64::from(x + 1));
        let held = |&(from, to): &(f64, f64)| (to.min(right) - from.max(left)).max(0.);
        let sum = self.0.iter().map(held).sum::<f64>();
        (sum * 255. / LINES as f64).round() as u32
    }
}

/// How far a corner cuts into a line `depth` below its edge.
fn cut((rx, ry): (i32, i32), depth: f64) -> f64 {
    let (rx, ry) = (f64::from(rx), f64::from(ry));
    if rx <= 0. || depth >= ry {
        return 0.;
    }
    let up = (ry - depth) / ry;
    rx * (1. - (1. - up * up).max(0.).sqrt())
}

/// Move a premultiplied pixel `share` of 255 of the way to `ink`.
pub(super) fn mix(pixel: &mut u32, ink: u32, share: u32) {
    let channel = |shift: u32| {
        let (from, to) = (*pixel >> shift & 255, ink >> shift & 255);
        ((from * (255 - share) + to * share + 127) / 255) << shift
    };
    *pixel = channel(24) | channel(16) | channel(8) | channel(0);
}
