//! Where a touch of VoiceOver starts in an element, in the form of CSS's `transform-origin`.
//! The compiler checks a written point and the engine reads a computed one.

/// A place on one axis: a share of the element's size, then an offset in points.
pub type Place = (f32, f32);

/// The axis that a keyword belongs to. A number and `center` fit both.
#[derive(Clone, Copy, PartialEq)]
enum Axis {
    Across,
    Down,
}

fn place(word: &str) -> Option<(Place, Option<Axis>)> {
    let word = word.to_ascii_lowercase();
    let share = |share, axis| Some(((share, 0.0), axis));
    match word.as_str() {
        "left" => share(0.0, Some(Axis::Across)),
        "right" => share(1.0, Some(Axis::Across)),
        "top" => share(0.0, Some(Axis::Down)),
        "bottom" => share(1.0, Some(Axis::Down)),
        "center" => share(0.5, None),
        "0" => share(0.0, None),
        _ => match word.strip_suffix('%') {
            Some(percent) => share(exact_num::css_f32(percent)? / 100.0, None),
            None => Some(((0.0, exact_num::css_f32(word.strip_suffix("px")?)?), None)),
        },
    }
}

/// The place across the element, then the place down it. One value leaves the other axis in
/// the middle. Two keywords can come in either order.
pub fn parse(text: &str) -> Option<[Place; 2]> {
    let mut words = text.split_ascii_whitespace();
    let first = words.next()?;
    let second = words.next().unwrap_or("center");
    if words.next().is_some() {
        return None;
    }
    let ((a, a_axis), (b, b_axis)) = (place(first)?, place(second)?);
    if a_axis != Some(Axis::Down) && b_axis != Some(Axis::Across) {
        return Some([a, b]);
    }
    let keyword = |word: &str| word.bytes().all(|c| c.is_ascii_alphabetic());
    let crossed = a_axis != Some(Axis::Across) && b_axis != Some(Axis::Down);
    (crossed && keyword(first) && keyword(second)).then_some([b, a])
}
