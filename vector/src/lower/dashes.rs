//! The dashes of an outline that has a `pathLength`.

use super::*;

/// Restates dashes from units of `pathLength` in user units (SVG 2 §9.6.1). The outline counts as
/// `margin` user units longer than it is.
pub(crate) fn to_user_units(shape: &mut Shape, outline: &Geometry, path_length: f32, margin: f64) {
    let segments = outline.segments().into_iter().map(|s| match s {
        Seg::Move(x, y) => KSeg::Move(x, y),
        Seg::Line(x, y) => KSeg::Line(x, y),
        Seg::Cubic(a, b, c, d, e, f) => KSeg::Cubic(a, b, c, d, e, f),
        Seg::Close => KSeg::Close,
    });
    let length = svg::Path(segments.collect()).length();
    // A stroke whose dashes have no length is solid (SVG 2 §13.5.4).
    if length == 0.0 {
        shape.dashes.clear();
    }
    let unit = (length + margin) / f64::from(path_length);
    for n in shape.dashes.iter_mut().chain([&mut shape.dash_offset]) {
        *n = ((f64::from(*n) * unit) as f32).clamp(f32::MIN, f32::MAX);
    }
}
