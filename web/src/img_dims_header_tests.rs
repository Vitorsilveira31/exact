use super::decode;

fn svg(width: &str, height: &str) -> Vec<u8> {
    format!(r#"<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}"></svg>"#)
        .into_bytes()
}

/// Chrome 159 refuses the first group of lengths and uses 300 for a width, 150 for a height.
#[test]
fn an_svg_length_chrome_refuses_gives_no_size() {
    for (w, h) in [
        ("320 px", "240 px"),
        ("320 PX", "240px"),
        ("320.", "240."),
        ("\u{a0}320", "240\u{a0}"),
        ("", "240"),
        (".", "240"),
    ] {
        assert_eq!(decode(&svg(w, h)), None, "{w:?} {h:?}");
    }
    for (w, h) in [
        ("320", "240"),
        ("320px", "240PX"),
        ("\t320 ", " 240\n"),
        ("0320", "240.0"),
        ("320.000", " 240px "),
    ] {
        assert_eq!(decode(&svg(w, h)), Some((320, 240)), "{w:?} {h:?}");
    }
}

/// An SVG file is XML, so its names are case-sensitive: Chrome ignores `WIDTH` and does
/// not load an `<SVG>` root at all.
#[test]
fn svg_names_match_in_lower_case_only() {
    for file in [
        r#"<svg xmlns="http://www.w3.org/2000/svg" WIDTH="320" HEIGHT="240"></svg>"#,
        r#"<svg xmlns="http://www.w3.org/2000/svg" Width="320" height="240"></svg>"#,
        r#"<SVG xmlns="http://www.w3.org/2000/svg" width="320" height="240"></SVG>"#,
    ] {
        assert_eq!(decode(file.as_bytes()), None, "{file}");
    }
    let file = r#"<svg xmlns="http://www.w3.org/2000/svg" width="320PX" height="240"></svg>"#;
    assert_eq!(decode(file.as_bytes()), Some((320, 240)));
}

fn chunk(kind: &[u8; 4], data: &[u8]) -> Vec<u8> {
    let len = (data.len() as u32).to_be_bytes();
    [&len[..], kind, data, &[0; 4]].concat()
}

/// A big- or little-endian Exif directory holding one Orientation entry.
fn exif(little: bool, orientation: u16) -> Vec<u8> {
    let (s, l): (fn(u16) -> [u8; 2], fn(u32) -> [u8; 4]) = if little {
        (u16::to_le_bytes, u32::to_le_bytes)
    } else {
        (u16::to_be_bytes, u32::to_be_bytes)
    };
    let tag: &[u8] = if little { b"II" } else { b"MM" };
    [
        tag,
        &s(42),
        &l(8),
        &s(1),
        &s(0x0112),
        &s(3),
        &l(1),
        &s(orientation),
        &[0; 2],
        &l(0),
    ]
    .concat()
}

fn png(chunks: &[Vec<u8>]) -> Vec<u8> {
    let mut ihdr = 40u32.to_be_bytes().to_vec();
    ihdr.extend_from_slice(&20u32.to_be_bytes());
    ihdr.extend_from_slice(&[8, 2, 0, 0, 0]);
    let mut out = b"\x89PNG\r\n\x1a\n".to_vec();
    out.extend(chunk(b"IHDR", &ihdr));
    chunks.iter().for_each(|c| out.extend_from_slice(c));
    out.extend(chunk(b"IEND", &[]));
    out
}

/// Chrome 159 swaps the axes of a 40x20 PNG whose `eXIf` before `IDAT` says 5 to 8, and
/// ignores an `eXIf` after it.
#[test]
fn a_png_exif_orientation_before_its_data_swaps_the_axes() {
    let idat = chunk(b"IDAT", &[0; 6]);
    for little in [false, true] {
        for orientation in 5..=8 {
            let ex = chunk(b"eXIf", &exif(little, orientation));
            assert_eq!(decode(&png(&[ex.clone(), idat.clone()])), Some((20, 40)));
            assert_eq!(decode(&png(&[idat.clone(), ex])), Some((40, 20)));
        }
        for orientation in [1, 3, 4, 9] {
            let ex = chunk(b"eXIf", &exif(little, orientation));
            assert_eq!(decode(&png(&[ex, idat.clone()])), Some((40, 20)));
        }
    }
    let text = chunk(b"tEXt", b"Comment\0x");
    let ex = chunk(b"eXIf", &exif(false, 6));
    assert_eq!(
        decode(&png(&[text, ex.clone(), idat.clone()])),
        Some((20, 40))
    );
    let mut cut = png(&[ex, idat]);
    cut.truncate(40);
    assert_eq!(decode(&cut), Some((40, 20)));
    assert_eq!(decode(&png(&[])), Some((40, 20)));
}
