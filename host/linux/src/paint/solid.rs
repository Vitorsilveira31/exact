//! Boxes of one colour.
use super::*;

pub(super) fn corners(paint: &Paint) -> Radii {
    [
        (paint.top_left_x, paint.top_left_y),
        (paint.top_right_x, paint.top_right_y),
        (paint.bottom_right_x, paint.bottom_right_y),
        (paint.bottom_left_x, paint.bottom_left_y),
    ]
    .map(|(rx, ry)| (pixel(rx), pixel(ry)))
}

/// Queue a box of one colour as a quad, or tell that the caller has to draw it.
pub(super) fn solid(
    quads: &mut Vec<Quad>,
    rect: Rect,
    radii: Radii,
    clip: Clip,
    rgba: u32,
) -> bool {
    let seen = rect.intersect(clip.rect);
    if seen.is_empty() {
        return true;
    }
    let square = radii == SQUARE;
    // Keep doubled distances and their squared sum within signed 32 bits.
    if rgba & 255 != 255
        || clip.round.is_some()
        || radii != [(radii[0].0, radii[0].0); 4]
        || (!square && rect.w.max(rect.h) > MAX_EDGE)
        || quads.len() >= MAX_QUADS
    {
        return false;
    }
    quads.push(Quad {
        rect: if square { seen } else { rect },
        clip: seen,
        rgba,
        glyph: None,
        // All eight radii are equal. The shorter side bounds their diameter.
        radius: radii[0].0.clamp(0, rect.w.min(rect.h) / 2) as u16,
    });
    true
}
