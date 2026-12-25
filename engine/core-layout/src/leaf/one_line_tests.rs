//! A text that takes one line is asked no more at the widths where that line still fits.
use super::with_typography;
use exact_core::{
    layout_seam::{Constraints, LayoutKind, SessionInputs, TextRequest},
    style_ir::{StyleOperand, StylePropId as P, StyleValue as V},
    CoreSession, SlotId,
};
use std::{cell::Cell, rc::Rc};

/// Letters half as wide as the font is tall. A word wider than the line breaks inside, and the
/// width is rounded up to a whole pixel, as most hosts do.
fn host(r: &TextRequest<'_>) -> [f32; 3] {
    let letter = r.size / 2.;
    let line = r.leading.unwrap_or(1.25 * r.size);
    let fit = if r.width.is_finite() {
        ((r.width / letter) as usize).max(1)
    } else {
        usize::MAX
    };
    let (mut lines, mut column, mut widest) = (1, 0, 0);
    for word in r.text.split(' ').map(|w| w.chars().count()) {
        if r.min_content {
            widest = widest.max(word);
            continue;
        }
        if column > 0 && column + 1 + word <= fit {
            column += 1 + word;
        } else {
            lines += usize::from(column > 0) + word.saturating_sub(1) / fit;
            widest = widest.max(word.min(fit));
            column = word.saturating_sub(1) % fit + 1;
        }
        widest = widest.max(column);
    }
    if r.typography.clamp > 0 {
        lines = lines.min(r.typography.clamp as usize);
    }
    let baseline = 0.95 * r.size + (line - 1.25 * r.size) / 2.;
    [
        (widest as f32 * letter).ceil(),
        lines as f32 * line,
        baseline.min(lines as f32 * line),
    ]
}

struct Page {
    session: CoreSession,
    root: SlotId,
    text: SlotId,
    label: String,
    style: Vec<(P, V)>,
    asked: Rc<Cell<usize>>,
    host: Host,
}
type Host = fn(&TextRequest<'_>) -> [f32; 3];

impl Page {
    /// A scroller that a text fills, `width` sixty-fourths of a pixel wide.
    fn new(label: &str, style: &[(P, V)], width: i32) -> Self {
        Self::with_host(label, style, width, host)
    }

    fn with_host(label: &str, style: &[(P, V)], width: i32, host: Host) -> Self {
        let asked = Rc::new(Cell::new(0));
        let count = asked.clone();
        let mut session = SessionInputs {
            measure: Some(Rc::new(move |r: &TextRequest<'_>| {
                count.set(count.get() + 1);
                host(r)
            })),
            ..SessionInputs::from(1)
        }
        .session();
        let driver = with_typography(crate::driver_block_without_inline()).unwrap();
        session.set_layout_driver(Some(driver));
        let [mut root, mut text] = [SlotId::initial(0); 2];
        session
            .turn(|t| {
                let (block, any) = (LayoutKind::Scroll, Default::default());

                root = t.layout_node("root", None, block, Constraints::new(width, 6400), any)?;
                let scrolls = Some(StyleOperand::Value(V::Keyword(2)));
                t.set_style_value(root, P::OVERFLOW_X, scrolls)?;
                let (leaf, any) = (LayoutKind::Text, Default::default());
                text = t.layout_node("text", Some(root), leaf, Constraints::default(), any)?;
                for &(p, v) in style {
                    t.set_style_value(text, p, Some(StyleOperand::Value(v)))?;
                }
                t.set_text(text, label)
            })
            .unwrap();
        Self {
            session,
            root,
            text,
            label: label.into(),
            style: style.to_vec(),
            asked,
            host,
        }
    }

    /// Whether the host was asked again for this width. The box is that of a new page.
    fn asks_at(&mut self, width: i32) -> bool {
        let root = self.root;
        self.asks(width, |t| {
            t.constrain_root(root, Constraints::new(width, 6400))
        })
    }

    fn asks(
        &mut self,
        width: i32,
        edit: impl FnOnce(&mut exact_core::Turn<'_>) -> Result<(), exact_core::CoreFault>,
    ) -> bool {
        let before = self.asked.get();
        self.session.turn(edit).unwrap();
        let fresh = Page::with_host(&self.label, &self.style, width, self.host);
        for (kept, new) in [(self.root, fresh.root), (self.text, fresh.text)] {
            let boxes = |s: &CoreSession, id| (s.layout_output(id), s.layout_extended(id));
            assert_eq!(
                boxes(&self.session, kept),
                boxes(&fresh.session, new),
                "{:?} at {width}",
                self.label
            );
        }
        self.asked.get() > before
    }

    fn rename(&mut self, label: &str, width: i32) -> bool {
        self.label = label.into();
        let text = self.text;
        self.asks(width, |t| t.set_text(text, label))
    }
}

const fn points(property: P, n: f32) -> (P, V) {
    (property, V::Points(n.to_bits()))
}
/// "word word" is nine letters of 8 px.
const FONT: (P, V) = points(P::FONT_SIZE, 16.);
const LINE: i32 = 72 * 64;

#[test]
fn a_text_on_one_line_answers_from_the_width_of_that_line() {
    for style in [&[FONT][..], &[FONT, (P::LINE_HEIGHT, V::Length(24 * 64))]] {
        let mut page = Page::new("word word", style, 200 * 64);
        for width in [100 * 64, LINE, 90 * 64 + 7, LINE] {
            assert!(!page.asks_at(width), "{width}");
        }
        assert!(page.asks_at(LINE - 1), "a unit less than the line");
        assert!(page.asks_at(60 * 64), "two lines");
        assert!(!page.asks_at(80 * 64));
        assert!(page.asks_at(20 * 64), "broken inside its words");
        assert!(page.asks_at(30 * 64));
    }
}

#[test]
fn a_word_broken_inside_is_not_on_one_line() {
    let mut page = Page::new("unbreakable", &[FONT], 80 * 64);
    assert!(page.asks_at(79 * 64));
    assert!(page.asks_at(200 * 64));
    assert!(!page.asks_at(88 * 64));
}

#[test]
fn an_edit_is_asked_at_the_width_that_a_kept_answer_served() {
    let edits: [(&str, bool); 3] = [
        ("word words", true),
        ("a longer text", true),
        ("word", false),
    ];
    for (label, wraps) in edits {
        let mut page = Page::new("word word", &[FONT], 200 * 64);
        assert!(!page.asks_at(LINE));
        assert!(page.rename(label, LINE), "{label}");
        let height = page.session.layout_output(page.text).unwrap().rect.height;
        assert_eq!(height, if wraps { 40 } else { 20 } * 64, "{label}");
    }
    // Twice as wide, at a width where a smaller font took one line.
    let mut page = Page::new("word word", &[FONT], 200 * 64);
    assert!(!page.asks_at(100 * 64));
    let (text, (size, large)) = (page.text, points(P::FONT_SIZE, 32.));
    page.style = vec![(size, large)];
    assert!(page.asks(100 * 64, |t| {
        t.set_style_value(text, size, Some(StyleOperand::Value(large)))
    }));
}

#[test]
fn other_texts_are_asked_at_each_width() {
    let asks = |label: &str, style: &[(P, V)]| {
        let style: Vec<_> = [FONT].iter().chain(style).copied().collect();
        Page::new(label, &style, 200 * 64).asks_at(100 * 64)
    };
    assert!(!asks("word word", &[]));
    for style in [
        (P::LINE_CLAMP, V::Integer(2)),
        (P::TEXT_WRAP_STYLE, V::Keyword(1)),
        (P::LETTER_SPACING, V::Factor(1f32.to_bits())),
        (P::WHITE_SPACE, V::Keyword(1)),
        (P::WHITE_SPACE, V::Keyword(3)),
        (P::TEXT_OVERFLOW, V::Keyword(1)),
        (P::TEXT_BOX_TRIM, V::Keyword(3)),
        (P::LINE_HEIGHT, V::Length(2 * 64)),
        // An app's own font.
        (P::FONT_FAMILY, V::Keyword(8)),
    ] {
        assert!(asks("word word", &[style]), "{style:?}");
    }
    // A fallback font can make a line lower, but not one whose height is set.
    let set = (P::LINE_HEIGHT, V::Length(24 * 64));
    for label in [
        "w\u{f6}rd",
        "\u{201c}\u{17e}\u{2019}s\u{201d} \u{2014}\u{2026}",
    ] {
        assert!(!asks(label, &[]), "{label:?}");
    }
    for label in ["\u{6587}\u{5b57}", "\u{627}\u{644}", "\u{1f600} word"] {
        assert!(asks(label, &[]), "{label:?}");
        assert!(!asks(label, &[set]), "{label:?}");
    }
    assert!(!asks("word", &[set, (P::FONT_FAMILY, V::Keyword(8))]));
    for label in [
        "word\tword",
        " word",
        "word ",
        "word\u{a0}",
        "wo\u{ad}rd",
        "a\u{2028}b",
    ] {
        for style in [&[][..], &[set]] {
            assert!(asks(label, style), "{label:?}");
        }
    }
}

/// The terminal's rows are 16 px high whatever the style says, so two of them can be as high as one
/// line of the style.
#[test]
fn two_rows_as_high_as_one_line_height_are_two_lines() {
    let style = [FONT, (P::LINE_HEIGHT, V::Length(32 * 64))];
    let mut page = Page::with_host("a broken line", &style, 60 * 64, |r| {
        if r.width < 104. {
            [56., 32., 16.]
        } else {
            [104., 16., 16.]
        }
    });
    assert!(page.asks_at(200 * 64));
    assert_eq!(
        page.session.layout_output(page.text).unwrap().rect.height,
        16 * 64
    );
}
