//! Which font of a `font-family` list draws each part of a text.
use exact_text::grapheme::GraphemeState;
use std::ops::Range;

/// Give each grapheme cluster the first of `fonts` that has all of it, and join neighbours
/// (<https://drafts.csswg.org/css-fonts-4/#cluster-matching>). A cluster that no font has is
/// left to the first one, whose layout then asks the system for a font. The ranges count
/// UTF-16 units and leave out what the first font draws.
pub fn share(
    text: &[u16],
    fonts: usize,
    mut has: impl FnMut(usize, char) -> bool,
) -> Vec<(Range<usize>, usize)> {
    let mut found: Vec<(Range<usize>, usize)> = Vec::new();
    let mut state = GraphemeState::default();
    let mut cluster = Vec::new();
    let mut start = 0;
    let mut end = 0;
    let mut close = |cluster: &mut Vec<char>, range: Range<usize>| {
        let font = (0..fonts).find(|&font| cluster.iter().all(|&c| has(font, c)));
        cluster.clear();
        match (font.unwrap_or(0), found.last_mut()) {
            (0, _) => (),
            (font, Some((last, same))) if *same == font && last.end == range.start => {
                last.end = range.end;
            }
            (font, _) => found.push((range, font)),
        }
    };
    for c in char::decode_utf16(text.iter().copied()) {
        let c = c.unwrap_or(char::REPLACEMENT_CHARACTER);
        if state.advance(c) {
            close(&mut cluster, start..end);
            start = end;
        }
        // No font needs a glyph for these.
        if !c.is_control() && !matches!(c, '\u{200c}' | '\u{200d}' | '\u{fe00}'..='\u{fe0f}') {
            cluster.push(c);
        }
        end += c.len_utf16();
    }
    close(&mut cluster, start..end);
    found
}
