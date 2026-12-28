use exact_windows_editor::share::share;

/// The parts of `text` that a later font draws, where font `n` has the characters of `fonts[n]`.
fn shared(text: &str, fonts: &[&str]) -> Vec<(String, usize)> {
    let units: Vec<_> = text.encode_utf16().collect();
    let parts = share(&units, fonts.len(), |font, c| fonts[font].contains(c));
    let read = |(range, font)| (String::from_utf16(&units[range]).unwrap(), font);
    parts.into_iter().map(read).collect()
}

fn told(parts: &[(&str, usize)]) -> Vec<(String, usize)> {
    parts.iter().map(|&(s, n)| (s.into(), n)).collect()
}

#[test]
fn seeded_each_cluster_takes_the_first_font_that_has_it() {
    assert_eq!(shared("1:22", &["12:", "12:x"]), []);
    // Neighbours join, and a character after a surrogate pair keeps its place.
    assert_eq!(
        shared("aяж🌊1ж", &["a1", "яж", "яж🌊"]),
        told(&[("яж", 1), ("🌊", 2), ("ж", 1)])
    );
    // The system finds a font for what no font of the list has.
    assert_eq!(shared("a字я", &["a", "я"]), told(&[("я", 1)]));
}

#[test]
fn seeded_a_cluster_is_not_split_between_fonts() {
    // The first font has the letter and not its mark.
    assert_eq!(
        shared("ae\u{301}a", &["ae", "ae\u{301}"]),
        told(&[("e\u{301}", 1)])
    );
    // A joiner and a variation selector need no glyph.
    assert_eq!(
        shared("👩\u{200d}🔬❤\u{fe0f}", &["a", "👩🔬❤"]),
        told(&[("👩\u{200d}🔬❤\u{fe0f}", 1)])
    );
    // An unpaired surrogate is one unit.
    let units = [0xd83c, 0x44f];
    let parts = share(&units, 2, |font, c| (font == 1) == (c == 'я'));
    assert_eq!(parts, [(1..2, 1)]);
}
