//! The shaper against a browser that lays out the same font, and against itself where it says
//! that a text may be cut.
use exact_layout::{
    BidiLevel, DeterministicShaper, FeatureSetId, FontId, FontMetrics, FontStyle, Lang, Script,
    Segmentation, ShapeRequest, ShapedRun, Shaper, ShaperCapabilities,
};
use exact_text_tables::script;
use exact_uniform_text::{BundledShaper, Face};
use std::{cell::RefCell, ops::Range, rc::Rc};

fn styled(weight: u16, size: f32) -> FontStyle {
    FontStyle {
        weight,
        size,
        ..FontStyle::default()
    }
}

fn shape(text: &str, style: &FontStyle, target: Range<usize>) -> ShapedRun {
    let mut shaper = BundledShaper::default();
    let font = shaper.fallback(text, style, Lang(0))[0].1;
    let first = text.chars().find(|ch| ch.is_alphabetic()).unwrap_or(' ');
    let request = ShapeRequest {
        paragraph: text,
        shared: None,
        context: target.clone(),
        target,
        font,
        features: FeatureSetId(0),
        level: BidiLevel(0),
        script: Script(script(first) as u32),
        lang: Lang(0),
    };
    let run = shaper.shape(&request);
    assert!(request.accepts(&run), "{text}");
    run
}

fn width(run: &ShapedRun) -> f32 {
    run.glyphs.iter().map(|glyph| glyph.advance).sum()
}

struct Row {
    family: &'static str,
    text: &'static str,
    /// The width and the height of the text in the browser, and here.
    there: [f32; 2],
    here: [f32; 2],
}

/// Each row, for the weights `asked` gives.
fn rows(asked: impl Fn(u16) -> u16) -> Vec<Row> {
    let mut shaper = BundledShaper::default();
    let mut row = |row: &'static str| {
        let cells: Vec<_> = row.splitn(6, '\t').collect();
        let [family, weight, size, wide, tall, text] = cells[..] else {
            panic!("{row}")
        };
        let font = match family {
            "mono" => FontId::generic(2, false),
            "title" => FontId::generic(4, false),
            "italic" => FontId::generic(0, true),
            // A word of the backup is asked for as any other is.
            _ => FontId(0),
        };
        let style = FontStyle {
            font,
            ..styled(asked(weight.parse().unwrap()), size.parse().unwrap())
        };
        let run = shape(text, &style, 0..text.len());
        assert!(run.glyphs.iter().all(|glyph| glyph.id != 0), "{text}");
        let line = shaper.metrics(run.font);
        Row {
            family,
            text,
            there: [wide, tall].map(|side| side.parse().unwrap()),
            here: [width(&run), line.ascent + line.descent + line.line_gap],
        }
    };
    include_str!("widths.tsv")
        .lines()
        .skip(1)
        .map(&mut row)
        .collect()
}

/// A browser rounds a width up to 1/64 of a pixel, and advances to a whole unit of the font.
const WITHIN: f32 = 0.05;

#[test]
fn texts_are_as_wide_as_in_a_browser() {
    let rows = rows(|weight| weight);
    assert_eq!(rows.len(), 234);
    for row in rows {
        let ([here, _], [there, _]) = (row.here, row.there);
        assert!(
            (here - there).abs() < WITHIN,
            "{}: {here}, not {there}",
            row.text
        );
    }
}

#[test]
fn seeded_text_in_another_weight_is_refused() {
    let rows = rows(|weight| weight + 150);
    // Exchequer Mono is as wide in both weights, and Extra has one.
    for family in ["sans", "italic", "backup"] {
        let mut its = rows.iter().filter(|row| row.family == family);
        assert!(its.any(|row| (row.here[0] - row.there[0]).abs() >= WITHIN));
    }
}

#[test]
fn digits_have_one_width_where_the_text_asks_for_it() {
    let mut shaper = BundledShaper::default();
    let backup = shaper.fallback("ệ", &FontStyle::default(), Lang(0))[0].1;
    let mut widths = |font, features| {
        let request = ShapeRequest {
            paragraph: "0123456789",
            shared: None,
            context: 0..10,
            target: 0..10,
            font,
            features,
            level: BidiLevel(0),
            script: Script(0),
            lang: Lang(0),
        };
        let mut widths = shaper
            .shape(&request)
            .glyphs
            .iter()
            .map(|digit| digit.advance)
            .collect::<Vec<_>>();
        widths.sort_by(f32::total_cmp);
        widths.dedup();
        widths.len()
    };
    for font in [FontId(0), backup] {
        assert_eq!(widths(font, FeatureSetId::TABULAR), 1);
        // A plan of the one is not the other's.
        assert!(widths(font, FeatureSetId(0)) > 1);
    }
}

#[test]
fn a_text_cut_where_it_may_be_has_the_same_glyphs() {
    let text = "AVATAR Type -> f\u{301}e\u{301}, 10x20 office.";
    let style = styled(400, 17.);
    let whole = shape(text, &style, 0..text.len());
    let mut cuts = 0;
    let unsafe_at = whole.unsafe_to_break.as_ref().unwrap();
    for (at, glyph) in whole.glyphs.iter().enumerate().skip(1) {
        let cut = glyph.cluster as usize;
        if unsafe_at[at] || whole.glyphs[at - 1].cluster as usize == cut {
            continue;
        }
        cuts += 1;
        let before = shape(text, &style, 0..cut);
        let after = shape(text, &style, cut..text.len());
        let parts: Vec<_> = before.glyphs.iter().chain(&after.glyphs).collect();
        assert_eq!(
            parts,
            whole.glyphs.iter().collect::<Vec<_>>(),
            "cut at {cut}"
        );
    }
    assert!((10..text.len()).contains(&cuts), "{cuts} cuts");
}

#[test]
fn a_line_is_as_tall_as_in_a_browser() {
    for row in rows(|weight| weight) {
        // A word in the backup stands on a line of Explain Sans.
        if row.family != "backup" {
            assert_eq!(row.here[1], row.there[1], "{}", row.text);
        }
    }
    let mut shaper = BundledShaper::default();
    let style = styled(500, 13.);
    let mut line = |text| {
        let font = shaper.fallback(text, &style, Lang(0))[0].1;
        (font, shaper.metrics(font))
    };
    let ((plain, own), (backup, stands_in)) = (line("Viet"), line("Việt"));
    assert_ne!(plain, backup);
    assert_eq!(own, stands_in);
}

#[test]
fn an_index_holds_its_whole_face() {
    let mut shaper = BundledShaper::default();
    let mut face = |font: FontId, weight: u16| {
        let style = FontStyle {
            font,
            ..styled(weight, 16.)
        };
        Face::of(shaper.fallback("a", &style, Lang(0))[0].1.0)
    };
    assert_eq!(face(FontId(0), 600).absent(), None);
    assert_ne!(face(FontId(0), 600), face(FontId(0), 700));
    let resolved = FontId(face(FontId(0), 600).index());
    assert_eq!(face(resolved, 400), face(FontId(0), 600));
    assert_eq!(face(FontId::generic(2, false), 600).absent(), None);
    assert_eq!(face(FontId::generic(0, true), 600).absent(), None);
    for (family, italic, absent) in [
        (2, true, "in monospaced italics"),
        (1, false, "in a serif font"),
    ] {
        let face = face(FontId::generic(family, italic), 600);
        assert_eq!(face.absent(), Some(absent));
    }
}

/// A platform's shaper, whose one fallback font is number 7 of its catalogue.
struct Platform(Vec<ShapeRequest<'static>>);

impl Shaper for Platform {
    fn shape(&mut self, req: &ShapeRequest<'_>) -> ShapedRun {
        self.0.push(ShapeRequest {
            paragraph: "",
            shared: None,
            ..req.clone()
        });
        DeterministicShaper::default().shape(req)
    }

    fn metrics(&mut self, font: FontId) -> FontMetrics {
        DeterministicShaper { em: font.size() }.metrics(font)
    }

    fn primary(&mut self, style: &FontStyle) -> FontId {
        FontId(3).at_size(style.size)
    }

    fn fallback(&mut self, text: &str, style: &FontStyle, _: Lang) -> Vec<(Range<usize>, FontId)> {
        assert!(
            style
                .font
                .generic_spec()
                .is_none_or(|(family, _)| family < 4)
        );
        vec![(0..text.len(), FontId(7).at_size(style.size))]
    }

    fn word_boundaries(&mut self, _: &str, _: Lang) -> Option<Segmentation> {
        None
    }

    fn language(&mut self, _: &str) -> Lang {
        Lang(40)
    }

    fn capabilities(&self) -> ShaperCapabilities {
        DeterministicShaper::default().capabilities()
    }
}

#[test]
fn the_platforms_fonts_stand_in_for_what_the_bundled_one_does_not_have() {
    let platform = Rc::new(RefCell::new(Platform(vec![])));
    let mut shaper = BundledShaper::with_platform(platform.clone());
    let style = styled(700, 20.);
    let mut parts = |text: &str, style: &FontStyle| {
        let parts = shaper.fallback(text, style, Lang(0)).into_iter();
        let parts = parts.map(|(range, font)| (text[range].to_owned(), Face::of(font.0)));
        parts.collect::<Vec<_>>()
    };
    let backup = Face::of(
        BundledShaper::default().fallback("ệ", &style, Lang(0))[0]
            .1
            .0,
    );
    let (ours, theirs) = (Face::of(700), Face::lent(7));
    let row = |parts: &[(&str, Face)]| {
        let own = parts.iter().map(|(text, face)| (text.to_string(), *face));
        own.collect::<Vec<_>>()
    };
    assert_eq!(
        parts("all “plain” Łódź", &style),
        row(&[("all “plain” Łódź", ours)])
    );
    // A word is in one font, with the space after it.
    assert_eq!(
        parts("to Việt, by 日本ệ", &style),
        row(&[
            ("to ", ours),
            ("Việt, ", backup),
            ("by ", ours),
            ("日本", theirs),
            ("ệ", backup)
        ])
    );
    // Spaces and joiners stay with what is before them, and a character that is to look like an
    // emoji is not the bundled font's.
    assert_eq!(
        parts("a 日本 語, b ❤\u{fe0f}1\u{fe0f}\u{20e3}", &style),
        row(&[
            ("a ", ours),
            ("日本 語", theirs),
            (", b ", ours),
            ("❤\u{fe0f}1\u{fe0f}\u{20e3}", theirs)
        ])
    );
    // Beside Extra, which is heavy, another font is not light.
    let title = FontStyle {
        font: FontId::generic(4, false),
        ..styled(400, 20.)
    };
    let (extra, bold) = (parts("a", &title)[0].1, parts("ệ", &styled(600, 20.))[0].1);
    assert_eq!(
        parts("to Việt 日", &title),
        row(&[("to ", extra), ("Việt ", bold), ("日", theirs)])
    );
    assert_ne!(extra, parts("a", &style)[0].1);
    let mono = FontStyle {
        font: FontId::generic(2, true),
        ..style.clone()
    };
    assert_eq!(parts("slanted", &mono), row(&[("slanted", theirs)]));
    // The platform has the only other italic, and a word is in one font there too.
    let italic = FontStyle {
        font: FontId::generic(0, true),
        ..style.clone()
    };
    let slanted = parts("a", &italic)[0].1;
    assert_eq!(slanted.platform(), None);
    assert_eq!(
        parts("to Việt, “by” 日", &italic),
        row(&[
            ("to ", slanted),
            ("Việt, ", theirs),
            ("“by” ", slanted),
            ("日", theirs)
        ])
    );
    assert_eq!(
        shaper.primary(&mono),
        FontId(Face::lent(3).index()).at_size(20.)
    );

    let font = shaper.fallback("日", &style, Lang(0))[0].1;
    let request = ShapeRequest {
        paragraph: "日",
        shared: None,
        context: 0..3,
        target: 0..3,
        font,
        features: FeatureSetId(0),
        level: BidiLevel(0),
        script: Script(0),
        lang: shaper.language("ja"),
    };
    assert_eq!(shaper.shape(&request).font, font);
    // The platform is asked by its own numbers.
    let asked = &platform.borrow().0[0];
    assert_eq!((asked.font, asked.lang), (FontId(7).at_size(20.), Lang(40)));
}
