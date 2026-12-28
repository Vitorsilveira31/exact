//! Shrinking text, and the shaped paragraphs around it.
use super::with_text_fit;
use alloc::rc::Rc;
use core::cell::{Cell, RefCell};
use exact_core::{
    layout_seam::{Constraints, LayoutKind, SessionInputs, TextRequest},
    style_ir::{StyleOperand, StylePropId as P, StyleValue},
};
use exact_layout::DeterministicShaper;

const NOWRAP: StyleOperand = StyleOperand::Value(StyleValue::Keyword(2));

#[test]
fn a_shrinking_line_leaves_the_shaped_paragraphs_while_it_shrinks() {
    let measured = Rc::new(Cell::new(0));
    let count = measured.clone();
    let mut session = SessionInputs {
        measure: Some(Rc::new(move |r: &TextRequest<'_>| {
            assert_eq!(r.text, "Wednesday!", "a shaped paragraph is not measured");
            count.set(count.get() + 1);
            [r.size * 5., r.size, r.size]
        })),
        ..1.into()
    }
    .session();
    let shaper = Rc::new(RefCell::new(DeterministicShaper::default()));
    let driver = crate::attach_shaper(crate::driver_all_tier2(), shaper).unwrap();
    session.set_layout_driver(Some(with_text_fit(driver).unwrap()));
    let limit = Some(StyleOperand::Value(StyleValue::Factor(50_f32.to_bits())));
    let (label, paragraph) = session
        .turn(|turn| {
            let root = turn.layout_node(
                "",
                None,
                LayoutKind::Container,
                Constraints::new(75 * 64, 600 * 64),
                Default::default(),
            )?;
            let [label, paragraph] = ["Wednesday!", "Beside it"].map(|text| {
                turn.layout_node(
                    text,
                    Some(root),
                    LayoutKind::Text,
                    Constraints::default(),
                    Default::default(),
                )
            });
            let (label, paragraph) = (label?, paragraph?);
            let own = StyleOperand::Value(StyleValue::Length(20 * 64));
            turn.set_style_value(label, P::FONT_SIZE, Some(own))?;
            turn.set_style_value(label, P::TEXT_FIT, limit)?;
            turn.set_style_value(label, P::WHITE_SPACE, Some(NOWRAP))?;
            Ok((label, paragraph))
        })
        .unwrap();
    for shrinks in [true, false, true] {
        session
            .turn(|turn| turn.set_style_value(label, P::TEXT_FIT, limit.filter(|_| shrinks)))
            .unwrap();
        assert_eq!(session.glyph_lines(label).is_none(), shrinks);
        assert!(session.glyph_lines(paragraph).is_some());
        let output = session.layout_output(label).unwrap();
        // The line is five times its size wide, in a box of 75.
        let size = if shrinks { 15 } else { 20 };
        assert_eq!(output.font_size, size * 64);
        if shrinks {
            assert_eq!(output.rect.height, size * 64);
        }
    }
    assert!(measured.get() < 24, "{} measurements", measured.get());
}

#[test]
fn a_line_follows_its_words_in_a_box_that_stays() {
    let mut session = SessionInputs {
        // Neither the height nor the baseline follows the size.
        measure: Some(Rc::new(|r: &TextRequest<'_>| {
            [r.size * r.text.len() as f32 / 2., 20., 14.]
        })),
        ..1.into()
    }
    .session();
    session.set_layout_driver(Some(
        with_text_fit(crate::driver_block_without_inline()).unwrap(),
    ));
    let label = session
        .turn(|turn| {
            let label = turn.layout_node(
                "Wednesday!",
                None,
                LayoutKind::Text,
                Constraints::new(75 * 64, 20 * 64),
                Default::default(),
            )?;
            for (property, value) in [
                (P::FONT_SIZE, StyleValue::Length(20 * 64)),
                (P::TEXT_FIT, StyleValue::Factor(50_f32.to_bits())),
            ] {
                turn.set_style_value(label, property, Some(StyleOperand::Value(value)))?;
            }
            Ok(label)
        })
        .unwrap();
    let before = session.layout_output(label).unwrap();
    assert_eq!(before.font_size, 15 * 64);
    session.turn(|turn| turn.set_text(label, "Friday")).unwrap();
    let after = session.layout_output(label).unwrap();
    assert_eq!((after.rect, after.font_size), (before.rect, 20 * 64));
}

#[test]
fn a_host_that_rounds_widths_up_still_gets_the_largest_size() {
    // A box 1/64 px under 19 px has no room for a line of 19 px.
    for (width, size) in [(19 * 64, 19 * 64), (19 * 64 - 1, 18 * 64)] {
        let measured = Rc::new(Cell::new(0));
        let count = measured.clone();
        let measure = move |r: &TextRequest<'_>| {
            count.set(count.get() + 1);
            [r.size.ceil(), r.size, r.size]
        };
        let mut session = SessionInputs {
            measure: Some(Rc::new(measure)),
            ..1.into()
        }
        .session();
        let driver = with_text_fit(crate::driver_block_without_inline()).unwrap();
        session.set_layout_driver(Some(driver));
        let label = session
            .turn(|turn| {
                let label = turn.layout_node(
                    "W",
                    None,
                    LayoutKind::Text,
                    Constraints::new(width, 20 * 64),
                    Default::default(),
                )?;
                for (property, value) in [
                    (P::WHITE_SPACE, StyleValue::Keyword(2)),
                    (P::FONT_SIZE, StyleValue::Length(20 * 64 + 32)),
                    (P::TEXT_FIT, StyleValue::Factor(80_f32.to_bits())),
                ] {
                    turn.set_style_value(label, property, Some(StyleOperand::Value(value)))?;
                }
                Ok(label)
            })
            .unwrap();
        assert_eq!(session.layout_output(label).unwrap().font_size, size);
        assert!(measured.get() < 20, "{} measurements", measured.get());
    }
}

#[test]
fn a_line_takes_the_size_of_each_width_that_a_resize_gives_it() {
    let open = |width: i32| {
        let mut session = SessionInputs {
            measure: Some(Rc::new(|r: &TextRequest<'_>| [r.size * 5., r.size, r.size])),
            ..1.into()
        }
        .session();
        let driver = with_text_fit(crate::driver_block_without_inline()).unwrap();
        session.set_layout_driver(Some(driver));
        let (root, label) = session
            .turn(|turn| {
                let any = Default::default;
                let page = Constraints::new(width * 64, 600 * 64);
                let root = turn.layout_node("", None, LayoutKind::Container, page, any())?;
                let own = Constraints::default();
                let label =
                    turn.layout_node("Wednesday!", Some(root), LayoutKind::Text, own, any())?;
                for (property, value) in [
                    (P::FONT_SIZE, StyleValue::Length(20 * 64)),
                    (P::TEXT_FIT, StyleValue::Factor(50_f32.to_bits())),
                ] {
                    turn.set_style_value(label, property, Some(StyleOperand::Value(value)))?;
                }
                Ok((root, label))
            })
            .unwrap();
        (session, root, label)
    };
    let (mut kept, root, label) = open(200);
    // The line is a hundred wide at its own size and stops shrinking at fifty.
    for (width, size) in [
        (75, 15),
        (90, 18),
        (100, 20),
        (60, 12),
        (150, 20),
        (75, 15),
        (40, 10),
    ] {
        kept.turn(|turn| turn.constrain_root(root, Constraints::new(width * 64, 600 * 64)))
            .unwrap();
        let (fresh, _, new) = open(width);
        let output = kept.layout_output(label).unwrap();
        assert_eq!(output.font_size, size * 64, "{width}");
        assert_eq!(output, fresh.layout_output(new).unwrap(), "{width}");
    }
}

/// A host that breaks `text` into lines of whole characters. Each is half its size wide and each
/// line is as high as its size.
fn lines(r: &TextRequest<'_>) -> [f32; 3] {
    assert!(r.width >= 0., "a box of {} px", r.width);
    let em = r.size / 2.;
    let line = |width: f32| (width / em + 0.001) as usize;
    let words = || r.text.split(' ').map(str::len);
    let widest = words().max().unwrap_or(0);
    let fit = match r.width {
        _ if r.typography.whitespace == 2 => usize::MAX,
        width if width.is_finite() => line(width).max(1),
        _ => usize::MAX,
    };
    let (mut count, mut at, mut longest) = (1, 0, 0);
    for word in words() {
        let next = if at == 0 { word } else { at + 1 + word };
        if at > 0 && next > fit {
            count += 1;
            at = word;
        } else {
            at = next;
        }
        // A word that is too long breaks at the edge.
        while at > fit {
            count += 1;
            at -= fit;
        }
        longest = longest.max(at);
    }
    let clamp = r.typography.clamp;
    let shown = if clamp > 0 { count.min(clamp) } else { count };
    let width = if r.min_content { widest } else { longest };
    [width as f32 * em, shown as f32 * r.size, r.size]
}

/// Font size, box height, layout measurement count and whether any words were cut.
fn wrapped(text: &str, box_size: [i32; 2], style: &[(P, StyleValue)]) -> ([i32; 2], u32, bool) {
    let measured = Rc::new(Cell::new(0));
    let count = measured.clone();
    let mut session = SessionInputs {
        measure: Some(Rc::new(move |r: &TextRequest<'_>| {
            count.set(count.get() + 1);
            lines(r)
        })),
        ..1.into()
    }
    .session();
    let driver = with_text_fit(crate::driver_block_without_inline()).unwrap();
    session.set_layout_driver(Some(driver));
    let label = session
        .turn(|turn| {
            let any = Default::default;
            let page = Constraints::new(box_size[0] * 64, 600 * 64);
            let root = turn.layout_node("", None, LayoutKind::Container, page, any())?;
            let own = Constraints::default();
            let label = turn.layout_node(text, Some(root), LayoutKind::Text, own, any())?;
            let size = (P::FONT_SIZE, StyleValue::Length(20 * 64));
            let limit = (P::TEXT_FIT, StyleValue::Factor(50_f32.to_bits()));
            let height = (P::MAX_HEIGHT, StyleValue::Length(box_size[1] * 64));
            let height = (box_size[1] > 0).then_some(height);
            for &(property, value) in [size, limit].iter().chain(&height).chain(style) {
                turn.set_style_value(label, property, Some(StyleOperand::Value(value)))?;
            }
            Ok(label)
        })
        .unwrap();
    let output = session.layout_output(label).unwrap();
    let drawn = [output.font_size, output.rect.height];
    let calls = measured.get();
    let cut = session.layout_driver().unwrap().cuts_text(label);
    (drawn, calls, cut)
}

#[test]
fn a_text_that_wraps_shrinks_to_its_lines_its_height_and_its_longest_word() {
    let clamp = |lines| vec![(P::LINE_CLAMP, StyleValue::Integer(lines))];
    let words = "aaaa bbbb cccc dddd";
    let more = "aaaa bbbb cccc dddd eeee";
    let long = "aaaaaaaaaaaaaaa b";
    for (name, text, room, style, size, height) in [
        // Two words fit a line of 100 at 20, and a line of 9 characters stays 100 wide at 22.
        ("fits", words, [100, 0], clamp(2), 20 * 64, 40 * 64),
        // Three lines at 20. Two need a line of 9 characters: 80 / 4.5.
        ("two lines", words, [80, 0], clamp(2), 1137, 2 * 1137),
        // One line of 19 characters needs a size below the limit, which cuts the text.
        ("limit", words, [80, 0], clamp(1), 640, 640),
        ("no width", words, [0, 0], clamp(1), 640, 640),
        (
            "no limit to the lines",
            words,
            [80, 0],
            vec![],
            20 * 64,
            80 * 64,
        ),
        // Four lines of 20 are 80 high. Two lines of 17.77 are the first to fit 50.
        ("height", words, [80, 50], vec![], 1137, 50 * 64),
        // Three lines are 60 high at 20, and 50 at 16.67.
        ("clamp and height", more, [100, 50], clamp(3), 1067, 50 * 64),
        // Fifteen characters fit 120 at 16.
        ("word", long, [120, 0], vec![], 16 * 64, 32 * 64),
        (
            "a word that may break",
            long,
            [120, 0],
            vec![(P::OVERFLOW_WRAP, StyleValue::Keyword(1))],
            20 * 64,
            40 * 64,
        ),
    ] {
        let (drawn, measured, _) = wrapped(text, room, &style);
        assert_eq!(drawn, [size, height], "{name}");
        assert!(measured <= 60, "{name}: {measured} measurements");
    }
}

#[test]
fn truncation_uses_the_size_after_shrinking() {
    let clamp = [(P::LINE_CLAMP, StyleValue::Integer(2))];
    let text = "aaaa bbbb cccc dddd";
    for (width, expected) in [(80, false), (40, true)] {
        let ([size, _], _, cut) = wrapped(text, [width, 0], &clamp);
        assert!(size < 20 * 64);
        assert_eq!(cut, expected, "width {width}");
    }
}
