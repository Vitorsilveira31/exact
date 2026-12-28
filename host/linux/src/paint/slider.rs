//! A slider's rail, marks and thumb, for a window that paints itself.
use super::*;
use exact_core_engine::{forms::FormState, CoreEngine, TerminalCompanion};

/// The engine that holds a slider's `list`.
pub trait Suggestions {
    fn track_marks(
        &self,
        scene: &Snapshot,
        companion: &TerminalCompanion,
        node: u32,
    ) -> Option<(FormState, Vec<f64>)>;
}

impl<const D: bool, const E: bool, const R: bool, const S: u32> Suggestions
    for CoreEngine<D, E, R, S>
{
    fn track_marks(
        &self,
        scene: &Snapshot,
        companion: &TerminalCompanion,
        node: u32,
    ) -> Option<(FormState, Vec<f64>)> {
        self.track_marks(scene, companion, node)
    }
}

/// Where the track shows a mark, from 0 to 1.
fn marks(view: &View<'_>, node: u32, track: Rect) -> Vec<f32> {
    let engine = view.suggestions;
    let read = engine.and_then(|e| e.track_marks(view.snapshot, view.companion, node));
    let Some((state @ FormState::Range { min, max, .. }, marks)) = read else {
        return Vec::new();
    };
    let shown = state.spaced(&marks, track.w.into()).iter();
    shown
        .map(|at| ((at - min) / (max - min).max(f64::EPSILON)) as f32)
        .collect()
}

pub(crate) fn slider_track(bounds: Rect) -> Rect {
    let inset = (bounds.w / 2).min(12);
    Rect::new(
        bounds.x + inset,
        bounds.y + bounds.h / 2 - 2,
        bounds.w - inset * 2,
        4,
    )
}

#[allow(clippy::too_many_arguments)]
pub(super) fn draw<const HARDWARE: bool>(
    view: &View<'_>,
    frame: &mut Frame,
    id: u32,
    rect: Rect,
    clip: Clip,
    (palette, alpha, flags): (Palette, u32, u32),
    batch: &mut Option<&mut Vec<Quad>>,
    native: &mut impl Native,
) {
    let held = view.slider.filter(|&(node, _)| node == id);
    let position = held.map_or_else(
        || {
            let shown = view.snapshot.row::<Authored>(id);
            shown.map_or(0., |(row, _)| row.value.min(1_000_000) as f32 / 1_000_000.)
        },
        |(_, position)| position,
    );
    let rail = palette.tone(Tone::Edge, [0x909999ff, 0x899594ff]);
    let accent = if flags & flag::DISABLED != 0 {
        rail
    } else {
        palette.tone(Tone::Accent, [0x0067c0ff, 0x60cdffff])
    };
    let track = slider_track(rect);
    let rtl = flags & flag::LAYOUTRTL != 0;
    let w = pixel(position * track.w as f32);
    let done = Rect { w, ..track }.mirror(track, rtl);
    let x = if rtl { done.x } else { done.x + w };
    let y = track.y + 2;
    let grid = native.grid();
    let clip = grid.clip(clip.within(rect));
    // Under the rail, where the thumb covers the mark of its value.
    let marks = marks(view, id, track).into_iter().map(|at| {
        let x = track.x + pixel(at * track.w as f32) - 1;
        let mark = Rect::new(x, track.y + track.h + 2, 2, 4);
        (mark.mirror(track, rtl), rail)
    });
    for (part, color) in marks.chain([
        (track, rail),
        (done, accent),
        (Rect::new(x - 9, y - 9, 18, 18), rail),
        (Rect::new(x - 8, y - 8, 16, 16), palette.canvas()),
        (Rect::new(x - 5, y - 5, 10, 10), accent),
    ]) {
        let part = grid.rect(part);
        let radius = part.w.min(part.h) / 2;
        let round = [(radius, radius); 4];
        let ink = faded(color, alpha);
        let queued = batch
            .as_mut()
            .is_some_and(|q| solid(q, part, round, clip, ink));
        if !queued {
            finish::<HARDWARE>(frame, batch, native);
            frame.fill(part, round, clip, ink);
        }
    }
}
