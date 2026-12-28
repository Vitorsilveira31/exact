//! CSS `scale` values shared by the style engine and native presentation.

/// The horizontal and vertical factors. One factor sets both axes. Each is a
/// number or a percentage.
pub fn parse(text: &str) -> Option<[f32; 2]> {
    let factor = |word: &str| match word.strip_suffix('%') {
        Some(percent) => exact_num::css_f64(percent)
            .map(|n| (n / 100.0) as f32)
            .filter(|n| n.is_finite()),
        None => exact_num::css_f32(word),
    };
    let mut words = text.split_ascii_whitespace();
    let x = factor(words.next()?)?;
    let y = words.next().map_or(Some(x), factor)?;
    words.next().is_none().then_some([x, y])
}
