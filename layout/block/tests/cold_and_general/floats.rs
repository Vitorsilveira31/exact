//! Widths of the content of blocks with floats.
use super::*;

/// A float whose negative margin is larger than itself takes no width from the boxes beside it.
/// The widths are Chromium's, and Firefox's but for the case it names.
#[test]
fn a_float_counts_no_less_than_nothing_in_the_width_of_the_content() {
    use FloatSide::{Left, None as InFlow, Right};
    let held = |side, width, margin, clear| {
        let mut s = style(Display::Block);
        (s.float, s.size, s.margin[3]) = (side, [px(width), px(5.)], px(margin));
        s.clear = if clear {
            ClearSide::Left
        } else {
            ClearSide::None
        };
        if side == InFlow {
            s.overflow = [Overflow::Hidden; 2];
        }
        s
    };
    let float = |side, width, margin| held(side, width, margin, false);
    let clearing = |side, width, margin| held(side, width, margin, true);
    let beside = || float(InFlow, 30., 0.);
    let cases = [
        (vec![float(Left, 50., 0.), float(Right, 0., -20.)], 50.),
        (vec![float(Left, 50., 0.), float(Left, 10., -20.)], 50.),
        (vec![float(Left, 10., -20.), beside()], 30.),
        (vec![float(Right, 10., -20.), beside()], 30.),
        (vec![float(Right, 10., -4.), beside()], 36.),
        (
            vec![float(Left, 50., 0.), float(Left, 10., -20.), beside()],
            80.,
        ),
        (
            vec![float(Left, 10., -30.), float(Right, 20., -5.), beside()],
            45.,
        ),
        // Wider than the room.
        (vec![float(Left, 400., -20.), beside()], 410.),
        // After a `clear`. Firefox gives the first 80px.
        (
            vec![float(Left, 50., 0.), clearing(Left, 20., -30.), beside()],
            50.,
        ),
        (vec![float(Left, 50., 0.), clearing(Left, 20., -30.)], 50.),
        (vec![float(Left, 10., -20.), clearing(InFlow, 30., 0.)], 30.),
        (
            vec![float(Left, 10., -20.), clearing(Right, 50., 0.), beside()],
            80.,
        ),
    ];
    for (i, (kids, expected)) in cases.into_iter().enumerate() {
        let mut around = style(Display::Block);
        around.size[0] = LengthValue::Keyword(SizeKeyword::MaxContent);
        let kids = kids.into_iter().map(|s| node(s, vec![])).collect();
        let root = node(style(Display::Block), vec![node(around, kids)]);
        for budget in [u32::MAX, 1] {
            let width = boxes(&solve(&root, budget))[1][2];
            assert_eq!(width, expected, "case {i}, budget {budget}");
        }
    }
}
