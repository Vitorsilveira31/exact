//! The drawn pixels of labels, kept while frames show them.
use super::{lay, words, Ink, Software};
use display::{Frame, Rect};
use std::collections::{HashMap, HashSet};
use std::ops::Range;
use windows::{
    core::{Interface, Result},
    Win32::Graphics::{Direct2D::Common::D2D1_COLOR_F, DirectWrite::IDWriteTextLayout},
};
use windows_numerics::Matrix3x2;

pub(super) struct Drawn {
    /// Held so that no other layout can take its address.
    _layout: IDWriteTextLayout,
    color: D2D1_COLOR_F,
    transform: Matrix3x2,
    /// What was drawn. Its `y` counts from the whole pixel where the layout starts.
    area: Rect,
    /// Premultiplied `0xAARRGGBB`.
    pub pixels: Vec<u32>,
    /// The line of `area` and the part of `pixels` that each run of ink takes, from the top.
    runs: Vec<(i32, Range<usize>)>,
    frame: u64,
}

/// Labels by the address of their layout and their place across. The same text can stand in
/// several columns of one frame.
#[derive(Default)]
pub(super) struct Kept {
    pub labels: HashMap<(usize, u32), Drawn>,
    /// How many pixels `labels` holds.
    size: usize,
}

impl Kept {
    /// Forget what no frame since `recent` drew.
    pub fn begin(&mut self, recent: u64) {
        self.labels.retain(|_, drawn| drawn.frame >= recent);
        self.size = self.labels.values().map(|drawn| drawn.pixels.len()).sum();
    }

    /// The pixels of this label, if they are the ones that it shows now.
    fn current(&mut self, ink: &Ink) -> Option<&mut Drawn> {
        let (top, transform, place) = ink.level();
        self.labels.get_mut(&place).filter(|drawn| {
            let seen = above(ink.bounds, top);
            drawn.color == ink.color
                && drawn.transform == transform
                && drawn.area.intersect(seen) == seen
        })
    }

    /// Draw together the labels whose pixels are missing. Leave out a label that would take more
    /// pixels than the frame has left for all of them.
    pub fn gather<'a>(
        &mut self,
        software: &mut Software,
        frame: &Frame,
        inks: impl Iterator<Item = &'a Ink>,
        now: u64,
    ) -> Result<()> {
        let mut missing: Vec<(&Ink, Rect)> = Vec::new();
        let mut pixels = Vec::new();
        let mut places = HashSet::new();
        for ink in inks {
            let (.., place) = ink.level();
            if self.current(ink).is_some() || !places.insert(place) {
                continue;
            }
            if let Some(old) = self.labels.remove(&place) {
                self.size -= old.pixels.len();
            }
            let size = ink.whole.w as usize * ink.whole.h as usize;
            if self.size + size <= frame.width as usize * frame.height as usize {
                self.size += size;
                missing.push((ink, ink.whole));
                pixels.push(vec![0; size]);
            }
        }
        software.rows(&missing, |index, x, y, row| {
            let area = missing[index].1;
            let start = (y - area.y) as usize * area.w as usize + (x - area.x) as usize;
            for (kept, drawn) in pixels[index][start..].iter_mut().zip(words(row)) {
                *kept = drawn;
            }
        })?;
        for ((ink, area), pixels) in missing.into_iter().zip(pixels) {
            let (top, transform, place) = ink.level();
            let drawn = Drawn {
                _layout: ink.layout.clone(),
                color: ink.color,
                transform,
                area: above(area, top),
                runs: runs(&pixels, area.w as usize),
                pixels,
                frame: now,
            };
            self.labels.insert(place, drawn);
        }
        Ok(())
    }

    /// Paint the label from its kept pixels, and draw them first if they are missing. Return
    /// false if there is no room to keep them.
    pub fn paint(
        &mut self,
        software: &mut Software,
        frame: &mut Frame,
        ink: &Ink,
        now: u64,
    ) -> Result<bool> {
        if self.current(ink).is_none() {
            self.gather(software, frame, std::iter::once(ink), now)?;
        }
        let Some(drawn) = self.current(ink) else {
            return Ok(false);
        };
        drawn.frame = now;
        let (top, ..) = ink.level();
        let area = drawn.area;
        for (line, run) in &drawn.runs {
            let x = area.x + run.start as i32 - line * area.w;
            let row = drawn.pixels[run.clone()].iter().copied();
            lay(frame, ink, x, area.y + top + line, row);
        }
        Ok(true)
    }
}

impl Ink {
    /// The whole pixel where the layout starts, the transform from there, and the place in
    /// [`Kept::labels`]. Glyphs keep their pixels when a label moves down by whole pixels.
    /// Across, a new place can round a glyph to another subpixel.
    fn level(&self) -> (i32, Matrix3x2, (usize, u32)) {
        let top = self.transform.M32.floor();
        let transform = Matrix3x2 {
            M32: self.transform.M32 - top,
            ..self.transform
        };
        let place = (self.layout.as_raw() as usize, transform.M31.to_bits());
        (top as i32, transform, place)
    }
}

fn above(rect: Rect, top: i32) -> Rect {
    Rect {
        y: rect.y - top,
        ..rect
    }
}

/// Where each line of `pixels` has ink, in blocks of eight, because a run costs more to start than
/// a few clear pixels cost to blend.
fn runs(pixels: &[u32], width: usize) -> Vec<(i32, Range<usize>)> {
    let mut runs: Vec<(i32, Range<usize>)> = Vec::new();
    for (line, row) in (0..).zip(pixels.chunks_exact(width)) {
        let mut end = line as usize * width;
        for block in row.chunks(8) {
            let start = end;
            end += block.len();
            if block.iter().fold(0, |all, ink| all | ink) == 0 {
                continue;
            }
            match runs.last_mut() {
                Some((last, run)) if *last == line && run.end == start => run.end = end,
                _ => runs.push((line, start..end)),
            }
        }
    }
    runs
}
