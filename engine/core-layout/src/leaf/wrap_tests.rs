use super::*;
use exact_core::{
    layout_seam::{Constraints, SessionInputs, TextRequest},
    style_ir::{
        Align, Display, FlexDirection, StyleOperand, StylePropId as P, StyleSite, StyleValue as V,
    },
};

const LINE: i32 = 20 * 64;

/// Ten points a letter and twenty a line, broken between words.
fn measure(r: &TextRequest<'_>) -> [f32; 3] {
    let (mut lines, mut line, mut widest) = (1, 0., 0_f32);
    for word in r.text.split(' ') {
        let word = word.len() as f32 * 10.;
        let joined = if line > 0. { line + 10. + word } else { word };
        if line > 0. && joined > r.width {
            (lines, line) = (lines + 1, word);
        } else {
            line = joined;
        }
        widest = widest.max(line);
    }
    [widest, lines as f32 * 20., 16.]
}

type Style = (P, V);

const NOWRAP: Style = (P::WHITE_SPACE, V::Keyword(2));
const NORMAL: Style = (P::WHITE_SPACE, V::Keyword(0));
const CLAMP: Style = (P::LINE_CLAMP, V::Integer(1));
const COLUMN: Style = (P::FLEX_DIRECTION, V::FlexDirection(FlexDirection::Column));
const TITLE: (LayoutKind, &str) = (LayoutKind::Text, "Go on without an account");
const SYMBOL: (LayoutKind, &str) = (LayoutKind::Image, "symbol:star");

/// A button in a row whose items keep their own height, and the ids of what it holds.
struct Fixture {
    session: exact_core::CoreSession,
    button: SlotId,
    held: Vec<SlotId>,
}

impl Fixture {
    fn new(own: &[Style], held: &[(LayoutKind, &str)]) -> Self {
        Self::with_title(own, "", held, false)
    }

    fn with_title(own: &[Style], title: &str, held: &[(LayoutKind, &str)], nested: bool) -> Self {
        let mut inputs = SessionInputs::from(1);
        inputs.native_button_sizing = true;
        inputs.measure = Some(Rc::new(measure));
        let mut session = inputs.session();
        session.set_layout_driver(Some(crate::driver_all_without_inline()));
        let (button, held) = session
            .turn(|t| {
                let mut node = |parent, kind, text| {
                    let space = Constraints::new(6400 * 64, 6400 * 64);
                    t.layout_node(text, parent, kind, space, StyleSite::default())
                };
                let root = node(None, LayoutKind::Container, "")?;
                let button = node(Some(root), LayoutKind::Button, title)?;
                let parent = if nested {
                    node(Some(button), LayoutKind::Container, "")?
                } else {
                    button
                };
                let held: Vec<_> = held
                    .iter()
                    .map(|&(kind, text)| node(Some(parent), kind, text))
                    .collect::<Result<_, _>>()?;
                let row = [
                    (P::DISPLAY, V::Display(Display::Flex)),
                    (P::ALIGN, V::Align(Align::FlexStart)),
                ];
                for (id, styles) in [(root, &row[..]), (button, own)] {
                    for &(property, value) in styles {
                        t.set_style_value(id, property, Some(StyleOperand::Value(value)))?;
                    }
                }
                Ok((button, held))
            })
            .unwrap();
        Self {
            session,
            button,
            held,
        }
    }

    fn set(&mut self, id: SlotId, property: P, value: Option<V>) {
        let value = value.map(StyleOperand::Value);
        self.session
            .turn(|t| t.set_style_value(id, property, value))
            .unwrap();
    }

    fn size(&self) -> [i32; 2] {
        let rect = self.session.layout_output(self.button).unwrap().rect;
        [rect.width, rect.height]
    }
}

fn button(own: &[Style], caption: &[Style], held: &[(LayoutKind, &str)]) -> [i32; 2] {
    let mut fixture = Fixture::new(own, held);
    let text = held.iter().position(|(kind, _)| *kind == LayoutKind::Text);
    let text = fixture.held[text.unwrap()];
    for &(property, value) in caption {
        fixture.set(text, property, Some(value));
    }
    fixture.size()
}

fn points(property: P, points: i32) -> Style {
    (property, V::Length(points * 64))
}

/// The height of a title of `lines` lines, 12 points around them, and no less than a button has.
fn height(lines: i32) -> i32 {
    (lines * LINE + 12 * 64).max(native_button_size()[1])
}

#[test]
fn a_button_grows_to_the_lines_of_a_title_that_its_width_breaks() {
    let [natural, one] = button(&[], &[], &[TITLE]);
    assert_eq!([natural, one], [(240 + 24) * 64, height(1)]);
    // The title has the width without the 12 points on both sides.
    for (width, lines) in [(400, 1), (264, 1), (263, 2), (164, 2), (124, 3), (20, 1)] {
        let size = button(&[NORMAL, points(P::WIDTH, width)], &[], &[TITLE]);
        assert_eq!(size, [width * 64, height(lines)], "{width}");
    }
}

#[test]
fn a_button_that_asks_for_one_line_or_a_height_keeps_it() {
    let one = height(1);
    let two = height(2);
    let platform = if cfg!(exact_host_appkit) { one } else { two };
    let width = points(P::WIDTH, 164);
    let no_clamp = (P::LINE_CLAMP, V::Integer(0));
    for (own, caption, height) in [
        (vec![], vec![], platform),
        (vec![NOWRAP], vec![], one),
        (vec![CLAMP], vec![], one),
        (vec![], vec![NOWRAP], one),
        (vec![], vec![CLAMP], one),
        (vec![NORMAL, points(P::HEIGHT, 34)], vec![], 34 * 64),
        (vec![NORMAL, points(P::MAX_HEIGHT, 40)], vec![], 40 * 64),
        (vec![NORMAL], vec![NOWRAP], one),
        (vec![NOWRAP], vec![NORMAL], two),
        (vec![], vec![NORMAL], two),
        // Each property comes from the nearest style that writes it.
        (vec![NOWRAP], vec![no_clamp], one),
        (vec![CLAMP], vec![NORMAL], one),
        (vec![NORMAL], vec![no_clamp], two),
        (vec![CLAMP, NORMAL], vec![no_clamp], two),
    ] {
        let own = [own, vec![width]].concat();
        let size = button(&own, &caption, &[TITLE]);
        assert_eq!(size, [164 * 64, height], "{own:?} {caption:?}");
    }
}

#[test]
fn the_first_text_that_shows_words_decides_the_lines() {
    let width = points(P::WIDTH, 164);
    let hidden = (P::DISPLAY, V::Display(Display::None));
    for (first, style) in [("Hidden", hidden), (" ", NORMAL)] {
        let held = [(LayoutKind::Text, first), TITLE];
        let mut fixture = Fixture::new(&[NORMAL, width], &held);
        let [skipped, title] = fixture.held[..] else {
            unreachable!()
        };
        fixture.set(skipped, style.0, Some(style.1));
        assert_eq!(fixture.size()[1], height(2), "{first:?}");
        fixture.set(title, NOWRAP.0, Some(NOWRAP.1));
        assert_eq!(fixture.size()[1], height(1), "{first:?}");
    }
}

#[test]
fn a_written_initial_value_lays_the_button_out_again() {
    let width = points(P::WIDTH, 164);
    let no_clamp = (P::LINE_CLAMP, V::Integer(0));
    for (own, (property, value)) in [(vec![NOWRAP], NORMAL), (vec![NORMAL, CLAMP], no_clamp)] {
        let mut fixture = Fixture::new(&[own, vec![width]].concat(), &[TITLE]);
        let title = fixture.held[0];
        for (value, lines) in [(None, 1), (Some(value), 2), (None, 1)] {
            fixture.set(title, property, value);
            assert_eq!(fixture.size()[1], height(lines), "{property:?} {value:?}");
        }
    }
}

#[test]
fn a_title_leaves_room_for_its_symbol_and_wraps_above_its_subtitle() {
    let with_symbol = [SYMBOL, TITLE];
    let [natural, one] = button(&[], &[], &with_symbol);
    let beside = natural - 240 * 64;
    assert!(beside > 24 * 64, "{beside}");
    assert_eq!(one, height(1));
    let width = |units: i32| [NORMAL, (P::WIDTH, V::Length(units))];
    let size = |room| button(&width(beside + room * 64), &[], &with_symbol)[1];
    assert_eq!([size(240), size(140), size(129)], [1, 2, 3].map(height));

    let own = [NORMAL, COLUMN, points(P::WIDTH, 164)];
    let stacked = [TITLE, (LayoutKind::Text, "It takes a minute or two")];
    let one = button(&own[..2], &[], &stacked)[1];
    let wrapped = button(&own, &[], &stacked)[1];
    assert_eq!(wrapped, one + 2 * LINE);
}

/// The host reports a face of one line, 15 points around the title and a symbol 30 points high.
#[test]
fn a_reported_face_keeps_its_own_distance_around_the_lines() {
    let height = |own: &[Style], face: (f32, f32)| {
        let mut fixture = Fixture::new(own, &[SYMBOL, TITLE]);
        let symbol = fixture.held[0];
        fixture.set(symbol, P::FONT_SIZE, Some(V::Length(30 * 64)));
        fixture
            .session
            .turn(|t| t.set_intrinsic_size(symbol, Some(face)))
            .unwrap();
        fixture.size()[1]
    };
    let width = points(P::WIDTH, 204);
    // Two lines are 40 points high, and the symbol beside them has room within that. AppKit does
    // not say how high its symbol is.
    let beside = if cfg!(exact_host_appkit) { 80 } else { 70 };
    assert_eq!(height(&[NORMAL], (300., 60.)), 60 * 64);
    assert_eq!(height(&[NORMAL, width], (300., 60.)), beside * 64);
    assert_eq!(height(&[NORMAL, COLUMN, width], (270., 84.)), 104 * 64);
}

#[test]
#[cfg(not(exact_host_appkit))]
fn a_side_that_the_author_pads_is_taken_once() {
    let left = points(P::PAD_LEFT, 40);
    // The box takes 40 points and UIKit 12 on the other side.
    for (width, lines) in [(292, 1), (291, 2), (182, 2), (181, 3)] {
        let size = button(&[left, points(P::WIDTH, width)], &[], &[TITLE]);
        assert_eq!(size, [width * 64, height(lines)], "{width}");
    }
}

#[test]
fn a_button_measures_its_own_words_like_a_text_child() {
    for width in [264, 263, 124] {
        let own = [NORMAL, points(P::WIDTH, width)];
        let mut direct = Fixture::with_title(&own, TITLE.1, &[], false);
        let child = Fixture::new(&own, &[TITLE]).size();
        assert_eq!(direct.size(), child, "{width}");
        for title in ["Go", TITLE.1] {
            direct
                .session
                .turn(|t| t.set_text(direct.button, title))
                .unwrap();
        }
        assert_eq!(direct.size(), child, "updated at {width}");
    }
}

#[test]
fn a_nested_caption_can_keep_its_title_on_one_line() {
    let own = [NORMAL, points(P::WIDTH, 164)];
    let mut nested = Fixture::with_title(&own, "", &[TITLE], true);
    assert_eq!(nested.size()[1], height(2));
    nested.set(nested.held[0], NOWRAP.0, Some(NOWRAP.1));
    assert_eq!(nested.size()[1], height(1));
}
