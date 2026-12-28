use super::*;

/// Every glyph of this font is a square. A path from the root of the disk stands for one in
/// the app's bundle.
const SQUARES: Face = Face {
    family: "Squares",
    source: concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../../layout/corpus/data/flow-square.ttf"
    ),
    weights: [400; 2],
    italic: false,
};
const INTER: &str = concat!(
    env!("CARGO_MANIFEST_DIR"),
    "/../../web/tests/fixtures/InterVariable.ttf"
);
const DECLARED: &[Face] = &[
    SQUARES,
    Face {
        family: "Text",
        source: INTER,
        weights: [100, 900],
        italic: false,
    },
    Face {
        family: "Light only",
        source: INTER,
        weights: [300; 2],
        italic: false,
    },
    Face {
        family: "Two faces",
        source: INTER,
        weights: [400; 2],
        italic: false,
    },
    Face {
        family: "Two faces",
        weights: [400; 2],
        italic: true,
        ..SQUARES
    },
    Face {
        family: "Lost",
        source: "assets/fonts/no.ttf",
        weights: [400; 2],
        italic: false,
    },
];

fn font(family: &str) -> Font<'_> {
    Font {
        family,
        weight: 400,
        italic: false,
        size: 32.0,
    }
}
fn draw(cluster: &str, font: Font<'_>) -> Option<Bitmap> {
    SystemGlyphs::new(DECLARED).rasterize(cluster, &font)
}
/// The ink of the bitmap, as a sum of its bytes.
fn ink(cluster: &str, font: Font<'_>) -> u64 {
    match draw(cluster, font).unwrap().pixels {
        Pixels::Alpha(bytes) | Pixels::Color(bytes) => bytes.into_iter().map(u64::from).sum(),
    }
}

#[test]
fn every_character_of_the_monospaced_font_is_as_wide_as_its_metrics_say() {
    let mut glyphs = SystemGlyphs::new(&[]);
    let mut odd = |family: &'static str, size: f32| -> Vec<char> {
        let font = Font {
            size,
            ..font(family)
        };
        let width = glyphs.metrics(&font).advance;
        let at = glyphs.find(&font);
        let own = &glyphs.fonts[at].1;
        (' '..='~')
            .filter(|c| (advance(&c.to_string(), own) - width).abs() > 0.001)
            .collect()
    };
    for points in [12.0, 13.0, 14.0] {
        for scale in [2.0, 3.0] {
            assert_eq!(odd("ui-monospace", points * scale), []);
            assert_ne!(odd("system-ui", points * scale), []);
        }
    }
}

#[test]
fn the_measures_grow_with_the_size() {
    let mut glyphs = SystemGlyphs::new(DECLARED);
    for family in ["ui-monospace", "Squares", "Text"] {
        let [small, large] = [20.0, 40.0].map(|size| {
            glyphs.metrics(&Font {
                size,
                ..font(family)
            })
        });
        assert!(small.advance > 5.0 && small.ascent > 10.0 && small.descent > 2.0);
        assert!(
            (large.advance / small.advance - 2.0).abs() < 0.05,
            "{family}"
        );
        assert!((large.ascent / small.ascent - 2.0).abs() < 0.05, "{family}");
    }
}

#[test]
fn a_declared_font_draws_its_own_glyph() {
    let [squares, text, system] =
        ["Squares", "Text", "system-ui"].map(|family| draw("a", font(family)).unwrap());
    // The square fills its bitmap but for the pixel of room around it.
    let Pixels::Alpha(pixels) = &squares.pixels else {
        panic!("a font with no colours")
    };
    let [width, height] = squares.size;
    let full = pixels.iter().filter(|byte| **byte == 255).count() as u32;
    assert!(full >= (width - 3) * (height - 3), "{squares:?}");
    assert_ne!(squares, system);
    assert_ne!(text, system);
    assert_ne!(text, squares);
    assert_eq!(draw("a", font("sQUARES")).unwrap(), squares);
}

#[test]
fn a_family_that_is_not_there_is_the_systems() {
    let system = draw("a", font("system-ui"));
    assert_eq!(draw("a", font("No such font")), system);
    assert_eq!(draw("a", font("Lost")), system);
    assert_ne!(draw("a", font("Courier New")), system);
}

#[test]
fn weight_and_slant_choose_the_face() {
    for family in ["ui-monospace", "system-ui", "Text", "Courier New"] {
        let weigh = |weight| {
            ink(
                "m",
                Font {
                    weight,
                    ..font(family)
                },
            )
        };
        assert!(weigh(400) < weigh(700), "{family}");
    }
    for family in ["ui-monospace", "system-ui", "Two faces", "Courier New"] {
        let [upright, slanted, both] = [(400, false), (400, true), (700, true)].map(|(w, i)| {
            draw(
                "l",
                Font {
                    weight: w,
                    italic: i,
                    ..font(family)
                },
            )
        });
        assert_ne!(upright, slanted, "{family}");
        assert!(family == "Two faces" || both != slanted, "{family}");
    }
    // A face stays inside the weights that its declaration gives it.
    let heavy = |family| {
        ink(
            "m",
            Font {
                weight: 900,
                ..font(family)
            },
        )
    };
    let light = Font {
        weight: 300,
        ..font("Text")
    };
    assert_eq!(heavy("Light only"), ink("m", light));
    assert!(heavy("Light only") < heavy("Text"));
}

#[test]
fn a_cluster_is_one_bitmap() {
    for family in ["ui-monospace", "Text"] {
        let [plain, one, two] = ["e", "\u{e9}", "e\u{301}"].map(|c| draw(c, font(family)));
        let [plain, one, two] = [plain, one, two].map(Option::unwrap);
        assert_eq!(one, two, "{family}");
        assert!(one.top > plain.top + 3, "{family}: no accent on {one:?}");
    }
    // No font has this pair in one glyph, so the mark is a glyph of its own.
    let [plain, marked] = ["x", "x\u{301}"].map(|c| draw(c, font("ui-monospace")).unwrap());
    assert!(marked.top > plain.top + 3, "{marked:?}");
    assert!(marked.size[0] < 2 * plain.size[0], "{marked:?}");
    // Two letters stand beside each other.
    let pair = draw("xx", font("ui-monospace")).unwrap();
    let advance = SystemGlyphs::new(&[])
        .metrics(&font("ui-monospace"))
        .advance;
    let wider = (pair.size[0] - plain.size[0]) as f32;
    assert!((wider - advance).abs() <= 1.0, "{wider} for {advance}");
    let [one, both] = ["x", "xx"].map(|text| ink(text, font("ui-monospace")));
    assert!(
        (both as f64 / one as f64 - 2.0).abs() < 0.1,
        "{both} for {one}"
    );
}

#[test]
fn an_emoji_brings_its_colours_and_a_letter_none() {
    for emoji in [
        "\u{1f1f3}\u{1f1f1}",
        "\u{1f469}\u{200d}\u{1f680}",
        "\u{1f600}",
    ] {
        let bitmap = draw(emoji, font("ui-monospace")).unwrap();
        let Pixels::Color(pixels) = &bitmap.pixels else {
            panic!("{emoji} without its colours")
        };
        let [width, height] = bitmap.size;
        assert_eq!(pixels.len() as u32, width * height * 4);
        assert!((24..64).contains(&width), "one glyph: {width}");
        let coloured = pixels.as_chunks::<4>().0.iter().filter(|p| p[0] != p[2]);
        assert!(coloured.count() > 50, "{emoji}");
        assert!(pixels.as_chunks::<4>().0.iter().all(|p| p[0] <= p[3]));
    }
    for letter in ["a", "\u{6f22}", "\u{5d0}"] {
        let bitmap = draw(letter, font("ui-monospace")).unwrap();
        assert!(matches!(bitmap.pixels, Pixels::Alpha(_)), "{letter}");
        assert!(ink(letter, font("ui-monospace")) > 0, "{letter}");
    }
}

#[test]
fn a_space_has_no_pixels_and_a_missing_character_no_bitmap() {
    assert_eq!(draw(" ", font("ui-monospace")).unwrap().size, [0; 2]);
    for missing in ["\u{10fffd}", "a\u{10fffd}"] {
        assert_eq!(draw(missing, font("ui-monospace")), None);
        assert_eq!(draw(missing, font("Squares")), None);
    }
}

#[test]
fn the_name_of_a_system_font_ignores_its_case() {
    let mut glyphs = SystemGlyphs::new(&[]);
    for [name, same] in [["UI-Monospace", "ui-monospace"], ["System-UI", "system-ui"]] {
        assert_eq!(glyphs.metrics(&font(name)), glyphs.metrics(&font(same)));
    }
}

#[test]
fn an_odd_size_draws_and_no_more_fonts_stay_than_the_limit() {
    let mut glyphs = SystemGlyphs::new(&[]);
    for size in [f32::NAN, -1.0, 0.0, f32::INFINITY] {
        let odd = Font {
            size,
            ..font("system-ui")
        };
        assert!(glyphs.metrics(&odd).ascent > 0.0, "{size}");
        let [width, height] = glyphs.rasterize("m", &odd).unwrap().size;
        assert!(width.max(height) <= MAX_PIXELS as u32, "{size}");
        assert!(glyphs.fonts.len() <= 2, "{size} is found again");
    }
    for size in 10..60 {
        let next = Font {
            size: size as f32,
            ..font("ui-monospace")
        };
        glyphs.metrics(&next);
        glyphs.rasterize("a", &next);
    }
    assert_eq!(glyphs.fonts.len(), MAX_FONTS);
}
