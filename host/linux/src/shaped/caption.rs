//! The lines of one label, placed as they were measured.
use super::*;
use crate::Rect;
use pangocairo::cairo;

/// Break a presenter's own layout exactly where the measurement did, and
/// return how far across its width the text sits.
pub(crate) fn fit(
    layout: &pango::Layout,
    meta: &TerminalNodeMeta,
    (face, cut): (&ParagraphFacts, pango::EllipsizeMode),
    alignment: u32,
    width: f32,
) -> f32 {
    let wrap = wraps(meta);
    layout.set_wrap(pango::WrapMode::WordChar);
    let offer = exact_scene::text::line_offer((width * 64.).round() as i32);
    layout.set_ellipsize(cut);
    // Pango wraps a line at a width that it cannot cut it to.
    let bounded = wrap || cut != pango::EllipsizeMode::None;
    layout.set_width(if bounded {
        units(offer as f32 / 64.)
    } else {
        -1
    });
    if face.clamp != 0 {
        layout.set_height(-(face.clamp.min(i32::MAX as u32) as i32));
    }
    if face.balance && wrap {
        balanced(layout, width.ceil() as i32);
    }
    crate::font::xalign(alignment, face.rtl == Some(true))
}

/// Text broken into lines at the width that it was measured with.
pub(crate) struct Caption {
    pub layout: pango::Layout,
    pub lines: Vec<(pango::LayoutLine, f64, f64)>,
    /// Where the lines begin within the control, in layout pixels.
    pub origin: (i32, i32),
    /// Everything the glyphs can touch, from the control's corner.
    pub ink: Rect,
}

pub(crate) fn px(units: i32) -> f64 {
    f64::from(units) / f64::from(pango::SCALE)
}

impl Caption {
    /// Place the lines of a fitted layout. `edges` lie between the box and its text, `room`
    /// is the height between them, and `row` the height that a single line gets.
    pub fn lay(
        layout: pango::Layout,
        (align, face): (f32, &ParagraphFacts),
        span: f32,
        edges: [f32; 4],
        room: i32,
        row: f32,
    ) -> Self {
        let span = f64::from(span);
        let height = layout.pixel_size().1;
        // A single line without its own height sits in the middle of the
        // row the worker gave it.
        let slack = if face.line_height.is_none() && layout.line_count() <= 1 {
            let least = (1.5 * face.size).ceil().min(row) as i32;
            (least.min(room) - height).max(0) / 2
        } else {
            0
        };
        let origin = (edges[3].round() as i32, edges[0].round() as i32 + slack);
        let mut lines = Vec::with_capacity(layout.line_count() as usize);
        let mut bounds: Option<Rect> = None;
        let mut iter = layout.iter();
        loop {
            if let Some(line) = iter.line_readonly() {
                let (ink, logical) = line.extents();
                let free = span - px(logical.width());
                // A line that is too long runs past the end of its box, whatever its alignment.
                let align = match free < 0. {
                    true => f64::from(u8::from(face.rtl == Some(true))),
                    false => f64::from(align),
                };
                let x = (free * align).round() - px(logical.x());
                let y = px(iter.baseline());
                let (left, top) = (x + px(ink.x()), y + px(ink.y()));
                let (right, bottom) = (left + px(ink.width()), top + px(ink.height()));
                let (l, t) = (left.floor() as i32, top.floor() as i32);
                let ink = Rect::new(l, t, right.ceil() as i32 - l, bottom.ceil() as i32 - t);
                bounds = Some(bounds.map_or(ink, |b| b.span(ink)));
                lines.push((line, x, y));
            }
            if !iter.next_line() {
                break;
            }
        }
        let mut ink = bounds.unwrap_or_default();
        ink.x += origin.0;
        ink.y += origin.1;
        Self {
            layout,
            lines,
            origin,
            ink,
        }
    }

    /// `ctx` draws in layout pixels with the control's corner at `(x, y)`.
    pub fn draw(&self, ctx: &cairo::Context, x: i32, y: i32) {
        let (x, y) = (f64::from(x + self.origin.0), f64::from(y + self.origin.1));
        for (line, dx, baseline) in &self.lines {
            ctx.move_to(x + dx, y + baseline);
            pangocairo::functions::show_layout_line(ctx, line);
        }
    }
}
