//! Edits of an item that its limits hold at one size. The size its content would give it still
//! counts in the initial free space of the line, of which flex factors that add up to less than 1
//! take a part (CSS Flexbox 1 §9.7). An edit whose record holds the size within the limits alone
//! would stop at the item.
use super::wrapping_columns::ONE_WORD;
use super::*;

const AUTO: LengthValue = LengthValue::Auto;

fn item(grow: f32, shrink: f32, limits: [LengthValue; 2]) -> BoxStyle {
    BoxStyle {
        flex_grow: grow,
        flex_shrink: shrink,
        min_size: [limits[0], AUTO],
        max_size: [limits[1], AUTO],
        ..style(Display::Block)
    }
}

/// Above other texts, a line of a text in the first style and an item in the second one, which is
/// a text or has it inside.
fn page(line: &BoxStyle, [first, second]: [&BoxStyle; 2], words: i32, inside: bool) -> Node {
    let second = if inside {
        node(second.clone(), vec![text(style(Display::Block), words)])
    } else {
        text(second.clone(), words)
    };
    let line = node(line.clone(), vec![text(first.clone(), 1), second]);
    let below = (0..40).map(|_| text(style(Display::Block), 2));
    block([line].into_iter().chain(below).collect())
}

fn wrapping(direction: FlexDirection) -> BoxStyle {
    BoxStyle {
        flex_wrap: FlexWrap::Wrap,
        ..flex(direction)
    }
}

/// The widths are those of browsers.
#[test]
fn an_item_takes_its_part_of_the_free_space_beside_one_held_at_a_width() {
    let [longest, short, long] = ONE_WORD;
    let held = item(1., 1., [px(100.); 2]);
    let mut widest = held.clone();
    widest.size[0] = LengthValue::Keyword(SizeKeyword::MaxContent);
    for line in [flex(FlexDirection::Row), wrapping(FlexDirection::Row)] {
        for (second, inside) in [(&held, false), (&held, true), (&widest, true)] {
            let first = item(0.25, 1., [AUTO; 2]);
            let tree = page(&line, [&first, second], longest, inside);
            let edits = [long, short, long, longest, long, short]
                .map(|words| Edit::Text(3 + usize::from(inside), words));
            assert_fresh(tree.clone(), &edits);
            let space = ConstraintSpace {
                available: [Available::Definite(units(320)), Available::MaxContent],
                ..Default::default()
            };
            let boxes = turns(&space, &tree, &edits, Lay::Edited).0;
            let widths = boxes[1..].iter().map(|b| [b[2].2.width, b[3].2.width]);
            let expected = [85, 100, 85, 85, 85, 100].map(|first| [units(first), units(100)]);
            assert!(widths.eq(expected), "{inside}");
        }
    }
}

/// An item whose width can change shows what the line reads of its content. An edit stops there
/// while it keeps the width: over the maximum, or without one.
#[test]
fn an_edit_stops_at_a_growing_item_whose_limits_differ() {
    let [longest, short, long] = ONE_WORD;
    for (max, edits) in [
        (px(100.), [long, longest, long, short]),
        (AUTO, [long, long, long, short]),
    ] {
        let styles = [item(0.25, 1., [AUTO; 2]), item(1., 1., [px(20.), max])];
        let line = flex(FlexDirection::Row);
        let tree = page(&line, styles.each_ref(), longest, false);
        let [work, _] = assert_fresh(tree, &edits.map(|words| Edit::Text(3, words)));
        assert!(work[2..=3].iter().all(|&edit| edit <= 8), "{work:?}");
    }
}

/// So do lines that shrink, columns, and items with one limit.
#[test]
fn an_edit_shows_beside_an_item_held_in_other_lines() {
    for direction in [FlexDirection::Row, FlexDirection::Column] {
        let row = direction == FlexDirection::Row;
        let turned = |v: [LengthValue; 2]| if row { v } else { [v[1], v[0]] };
        // 160, 40 and 120px on the main axis, or 160, 32 and 112px.
        let [longest, short, long] = if row { ONE_WORD } else { [10, 2, 7] };
        for wrap in [FlexWrap::Nowrap, FlexWrap::Wrap] {
            for limits in [[px(100.); 2], [px(100.), AUTO], [AUTO, px(100.)]] {
                // The first item's size, and the flex factors of both.
                for (size, [grow, shrink], factors) in [
                    (AUTO, [0.25, 1.], [1., 1.]),
                    (AUTO, [0.25, 1.], [0.5, 1.]),
                    (px(300.), [0., 0.25], [1., 1.]),
                    (px(300.), [0., 0.25], [1., 0.5]),
                    (px(300.), [0.25, 0.25], [0.25, 0.25]),
                ] {
                    let mut first = item(grow, shrink, [AUTO; 2]);
                    first.size = turned([size, AUTO]);
                    let mut second = item(factors[0], factors[1], [AUTO; 2]);
                    second.min_size = turned([limits[0], AUTO]);
                    second.max_size = turned([limits[1], AUTO]);
                    let line = BoxStyle {
                        size: if row { [AUTO; 2] } else { [px(40.), px(320.)] },
                        flex_wrap: wrap,
                        ..flex(direction)
                    };
                    for inside in [false, true] {
                        let tree = page(&line, [&first, &second], longest, inside);
                        let edits = [long, short, long, longest, long, short]
                            .map(|words| Edit::Text(3 + usize::from(inside), words));
                        assert_fresh(tree, &edits);
                    }
                }
            }
        }
    }
}

/// Content as wide as the maximum of an item takes part in the shares of the line, and wider
/// content does not. A share of less than a unit then goes to another item.
#[test]
fn an_edit_shows_in_the_shares_beside_an_item_that_reaches_its_maximum() {
    let [_, short, long] = ONE_WORD;
    for (max, room) in [(px(40.), 0.015625), (px(40.), 0.03125), (AUTO, 0.015625)] {
        let growing = item(1., 1., [AUTO; 2]);
        let texts = [item(1., 1., [AUTO, max]), growing.clone(), growing];
        let texts = texts.map(|style| text(style, short)).to_vec();
        let line = BoxStyle {
            size: [px(120. + room), AUTO],
            ..flex(FlexDirection::Row)
        };
        let edits = [long, short, long].map(|word| Edit::Text(2, word));
        assert_fresh(block(vec![node(line, texts)]), &edits);
    }
}

/// At its minimum an item takes part in the shrinking of its line, and under it does not, while it
/// has the minimum in both. Beside it an item that shrinks by a quarter then has another size
/// (CSS Flexbox 1 §9.7 step 2). The same edits of a row, and at a maximum in a line that grows.
#[test]
fn a_text_that_comes_to_its_minimum_changes_a_column_that_shrinks() {
    for (main, unit) in [(1, 16.), (0, 40.)] {
        for grows in [false, true] {
            let size = |n: f32| px(n * unit);
            let flexes = |part: f32| {
                let mut s = style(Display::Block);
                *(if grows {
                    &mut s.flex_grow
                } else {
                    &mut s.flex_shrink
                }) = part;
                s.min_size[main] = px(0.);
                s
            };
            let [mut line, mut first, mut beside, mut last] = [
                flex([FlexDirection::Row, FlexDirection::Column][main]),
                flexes(0.25),
                flexes(1.),
                flexes(1.),
            ];
            if grows {
                line.min_size[main] = size(20.);
                (first.size[main], last.max_size[main]) = (size(1.), size(5.));
            } else {
                line.max_size[main] = size(5.);
                (first.size[main], first.min_size[main]) = (size(7.), size(3.));
                last.min_size[main] = size(5.);
            }
            beside.size[main] = size(2.);
            let items = vec![node(first, vec![]), node(beside, vec![]), text(last, 3)];
            let tree = node(sized(size([20., 2.5][main]), AUTO), vec![node(line, items)]);
            let edits = [2, 5, 1, 5, 6, 5, 4].map(|words| Edit::Text(4, words));
            assert_fresh(tree.clone(), &edits);
            if main == 1 && !grows {
                let space = ConstraintSpace::default();
                let boxes = turns(&space, &tree, &edits, Lay::Edited).0;
                let heights = boxes[1..].iter().map(|b| b[2].2.height);
                assert!(heights.eq([48, 76, 48, 76, 72, 76, 48].map(units)));
            }
        }
    }
}
