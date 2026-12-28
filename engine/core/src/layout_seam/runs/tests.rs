use super::*;
use crate::layout_seam::tests::MockDriver;
use crate::style_ir::{Direction, Display, StylePropId as P, StyleValue as V};
use crate::CoreSession;

/// A paragraph with an element that holds an empty text, "b", a hidden text and "c".
fn paragraph(outer: &[(P, V)]) -> (CoreSession, SlotId, SlotId) {
    let mut s = CoreSession::new(1);
    s.set_layout_driver(Some(Box::<MockDriver>::default()));
    let empty = StyleSite::new(StyleIr::compile(&[]).unwrap());
    let ids = s.turn(|t| {
        let mut node = |text: &str, parent, styles: &[(P, V)]| {
            let kind = if text.is_empty() && parent != None {
                LayoutKind::AbsentText
            } else {
                LayoutKind::Text
            };
            let id = t.layout_node(text, parent, kind, Constraints::default(), empty.clone())?;
            for &(prop, value) in styles {
                t.set_style_value(id, prop, Some(StyleOperand::Value(value)))?;
            }
            Ok::<_, CoreFault>(id)
        };
        let root = node("", None, &[])?;
        node("a", Some(root), &[])?;
        let element = node("", Some(root), outer)?;
        node(
            " ",
            Some(element),
            &[(P::DISPLAY, V::Display(Display::None))],
        )?;
        node("b", Some(element), &[(P::PAD_LEFT, V::Length(2 * 64))])?;
        node("c", Some(element), &[])?;
        node(
            "d",
            Some(element),
            &[
                (P::DISPLAY, V::Display(Display::None)),
                (P::PAD_RIGHT, V::Length(64)),
            ],
        )?;
        node("e", Some(root), &[])?;
        Ok((root, element))
    });
    let (root, element) = ids.unwrap();
    (s, root, element)
}

/// The text of each run with the points before and after it, which are those of its scene row too.
fn rooms(s: &CoreSession, root: SlotId) -> Vec<(String, [f32; 2])> {
    let mut runs = Runs::default();
    s.layout
        .collect_descendant_runs(root, 0, &mut runs)
        .unwrap();
    for (run, (id, units)) in runs.list.iter().zip(&runs.rooms) {
        let row = s.layout.row(*id).unwrap();
        assert_eq!(row.room, *units, "{}", run.text);
        assert_eq!(run.room, units.map(points));
        let [before, after] = row.room;
        let extended = row.extended(None, &s.layout);
        let padding = extended.map_or([0; 4], |e| e.bounds.padding);
        assert_eq!(padding, [0, after, 0, before]);
    }
    runs.list
        .into_iter()
        .map(|run| (run.text, run.room))
        .collect()
}

#[test]
fn the_padding_of_an_element_stands_beside_its_first_and_last_shown_text() {
    let named = |texts: [(&str, [f32; 2]); 4]| texts.map(|(t, room)| (String::from(t), room));
    let sides = [
        (P::PAD_LEFT, V::Length(8 * 64)),
        (P::PAD_RIGHT, V::Length(4 * 64)),
    ];
    let (mut s, root, element) = paragraph(&sides);
    let padded = named([
        ("a", [0., 0.]),
        ("b", [10., 0.]),
        ("c", [0., 4.]),
        ("e", [0., 0.]),
    ]);
    assert_eq!(rooms(&s, root), padded);

    let mut refused = false;
    for keep in [false, true] {
        let turn = s.turn(|t| {
            t.set_style_value(element, P::PAD_LEFT, None)?;
            if keep {
                Ok(())
            } else {
                Err(CoreFault::DivByZero)
            }
        });
        refused |= turn.is_err();
        let left = if keep { 2. } else { 10. };
        assert_eq!(rooms(&s, root)[1].1, [left, 0.]);
    }
    assert!(refused);

    let relative = [
        (P::FONT_SIZE, V::Length(20 * 64)),
        (P::PAD_LEFT, V::Em(0.5f32.to_bits())),
        (P::PAD_RIGHT, V::Percent(5000)),
    ];
    let (s, root, _) = paragraph(&relative);
    assert_eq!(rooms(&s, root)[1].1, [12., 0.]);
    assert_eq!(rooms(&s, root)[2].1, [0., 0.]);

    // The left side of an element comes after its text where that reads from the right.
    let rtl = [
        sides[0],
        sides[1],
        (P::DIRECTION, V::Direction(Direction::Rtl)),
    ];
    let (s, root, _) = paragraph(&rtl);
    assert_eq!(rooms(&s, root)[1].1, [4., 2.]);
    assert_eq!(rooms(&s, root)[2].1, [0., 8.]);
}

#[test]
fn white_space_that_can_collapse_leaves_the_room_to_a_word() {
    let [normal, pre] = [0, 4];
    for (mode, texts, first, last) in [
        (normal, [" ", "b", "\n"], 1, 1),
        (pre, [" ", "b", "\n"], 0, 2),
        (normal, ["", " ", " "], 1, 2),
    ] {
        let mut s = CoreSession::new(1);
        s.set_layout_driver(Some(Box::<MockDriver>::default()));
        let empty = StyleSite::new(StyleIr::compile(&[]).unwrap());
        let root = s.turn(|t| {
            let (kind, space) = (LayoutKind::AbsentText, Constraints::default());
            let root = t.layout_node("", None, kind, space, empty.clone())?;
            let element = t.layout_node("", Some(root), kind, space, empty.clone())?;
            for (prop, value) in [
                (P::PAD_LEFT, V::Length(8 * 64)),
                (P::PAD_RIGHT, V::Length(4 * 64)),
                (P::WHITE_SPACE, V::Keyword(mode)),
            ] {
                t.set_style_value(element, prop, Some(StyleOperand::Value(value)))?;
            }
            for text in texts {
                t.layout_node(text, Some(element), LayoutKind::Text, space, empty.clone())?;
            }
            Ok(root)
        });
        let mut wanted = texts.map(|text| (String::from(text), [0.; 2]));
        wanted[first].1[0] = 8.;
        wanted[last].1[1] = 4.;
        assert_eq!(rooms(&s, root.unwrap()), wanted, "{mode}");
    }
}

#[test]
fn a_host_measures_the_room_in_front_of_the_text() {
    let seen = alloc::rc::Rc::new(core::cell::RefCell::new(Vec::new()));
    let texts = seen.clone();
    let platform = points::PlatformText(alloc::rc::Rc::new(move |request| {
        texts
            .borrow_mut()
            .extend(request.runs.iter().map(|r| String::from(r.text)));
        [10., 20., 15.]
    }));
    let runs =
        [("a ", [0., 0.]), ("b", [2.5, 4.]), ("", [1., 1.])].map(|(text, room)| OwnedTextRun {
            text: text.into(),
            room,
            ..Default::default()
        });
    let font = MeasureFont {
        size: font_size(LayoutKind::Text, &ComputedStyle::default()),
        typography: None,
        runs: Some(&runs),
    };
    platform.unwrapped("", font, i32::MAX).unwrap();
    assert_eq!(*seen.borrow(), ["a ", "\u{FDD0}2.5 4\u{FDD0}b", ""]);
}

#[test]
fn an_image_in_a_paragraph_has_its_width_in_front_of_a_word_joiner() {
    let (mut s, root, _) = paragraph(&[]);
    let empty = StyleSite::new(StyleIr::compile(&[]).unwrap());
    let image = s
        .turn(|t| {
            let space = Constraints::default();
            let image = t.layout_node("", Some(root), LayoutKind::Image, space, empty)?;
            for (side, points) in [(P::WIDTH, 12), (P::HEIGHT, 10)] {
                let length = StyleOperand::Value(V::Length(points * 64));
                t.set_style_value(image, side, Some(length))?;
            }
            Ok(image)
        })
        .unwrap();
    let runs = |s: &CoreSession| {
        let mut runs = Runs::default();
        s.layout
            .collect_descendant_runs(root, 0, &mut runs)
            .unwrap();
        runs.list
            .into_iter()
            .map(|r| (r.text, r.room))
            .collect::<Vec<_>>()
    };
    assert_eq!(runs(&s).last().unwrap(), &("\u{2060}".into(), [12., 0.]));
    let row = s.layout.row(image).unwrap();
    let padding = row.extended(None, &s.layout).unwrap().bounds.padding;
    assert_eq!(padding, [10 * 64, 0, 12 * 64, 12 * 64]);
    // The paragraph measures again when the image changes.
    let wide = Some(StyleOperand::Value(V::Length(20 * 64)));
    s.turn(|t| t.set_style_value(image, P::WIDTH, wide))
        .unwrap();
    assert_eq!(runs(&s).last().unwrap().1, [20., 0.]);
    s.turn(|t| t.remove(image)).unwrap();
    assert_eq!(runs(&s).last().unwrap().0, "e");
}
