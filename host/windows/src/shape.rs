//! The shape of a page while a person drags an edge of its window (LLP 1271.008 D11).

/// Left, top, right and bottom in pixels.
pub type Edges = [i32; 4];

/// The right edge, as `WM_SIZING` numbers the sides and corners.
pub const RIGHT: usize = 2;

/// The frame for a page at `ratio`, which is its width divided by its height.
///
/// `dragged` is the frame that Windows proposes, and `edge` the side or corner in the person's
/// hand. The opposite corner stays. `around` is what the frame adds to the page, `least` the
/// smallest frame, and `room` how far a side that follows may go. `None` if no frame has the shape
/// within these.
pub fn held(
    dragged: Edges,
    edge: usize,
    ratio: f64,
    around: [i32; 2],
    least: [i32; 2],
    room: Edges,
) -> Option<Edges> {
    let [left, top, right, bottom] = dragged;
    let (leftward, upward) = (matches!(edge, 1 | 4 | 7), matches!(edge, 3..=5));
    // The width that a page of this size has or needs, by each of its two sides.
    let widths = |[width, height]: [i32; 2]| {
        let across = f64::from(width - around[0]);
        [across, f64::from(height - around[1]) * ratio]
    };
    let across = if leftward {
        right - room[0]
    } else {
        room[2] - left
    };
    let down = if upward {
        bottom - room[1]
    } else {
        room[3] - top
    };
    let [across, down] = widths([across, down]);
    let most = across.min(down).floor();
    let [across, down] = widths(least);
    let least = across.max(down).ceil();
    if least > most {
        return None;
    }
    // The top and the bottom edge change the height, and the width follows.
    let asked = widths([right - left, bottom - top])[usize::from(matches!(edge, 3 | 6))];
    let width = asked.clamp(least, most).round();
    let height = (width / ratio).round() as i32 + around[1];
    let width = width as i32 + around[0];
    let (left, right) = match leftward {
        true => (right - width, right),
        false => (left, left + width),
    };
    let (top, bottom) = match upward {
        true => (bottom - height, bottom),
        false => (top, top + height),
    };
    Some([left, top, right, bottom])
}
