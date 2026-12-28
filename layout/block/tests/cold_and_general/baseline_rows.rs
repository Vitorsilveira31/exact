//! Rows that align their items at a baseline. The boxes are Chromium's.
use super::implicit_column::{assert_cold_with_flex, box_of};
use super::*;
use LengthValue::Auto;

fn baseline_row(edit: impl Fn(&mut BoxStyle), items: Vec<Node>) -> Node {
    let mut row = style(Display::Flex);
    row.align_items = AlignItems::Baseline;
    edit(&mut row);
    node(row, items)
}

fn padded(top: f32, items: Vec<Node>) -> Node {
    let mut item = style(Display::Block);
    item.padding[0] = px(top);
    node(item, items)
}

/// Two words a line.
fn words(width: f32) -> Node {
    let mut words = style(Display::Block);
    words.size[0] = px(width);
    text(words)
}

fn assert_cold_boxes(root: impl Fn() -> Node, expected: &[[f32; 4]]) {
    assert_cold_with_flex(&root());
    assert_boxes(root(), expected);
}

/// The line is as high as what its items have above and below the baseline together. A box
/// without lines stands on its lower edge, and an item with an `auto` margin takes no part.
#[test]
fn items_share_the_baseline_of_their_first_lines() {
    let row = || {
        let mut centered = box_of(20., 20.);
        centered.0.align_self = AlignSelf::Center;
        let mut apart = box_of(20., 20.);
        apart.0.margin[0] = Auto;
        let mut lifted = box_of(30., 10.);
        lifted.0.margin[2] = px(5.);
        let items = vec![
            words(80.),
            padded(10., vec![words(120.)]),
            lifted,
            centered,
            apart,
        ];
        baseline_row(|_| {}, items)
    };
    assert_cold_boxes(
        row,
        &[
            [0., 0., 320., 58.],
            [0., 10., 80., 48.],
            [80., 0., 120., 42.],
            [0., 10., 120., 32.],
            [200., 16., 30., 10.],
            [230., 19., 20., 20.],
            [250., 38., 20., 20.],
        ],
    );
}

#[test]
fn a_baseline_row_gives_its_own_baseline_to_a_row_around_it() {
    let row = || {
        let inner = |edit: fn(&mut BoxStyle)| {
            let items = vec![box_of(10., 20.), words(40.)];
            baseline_row(edit, items)
        };
        let items = vec![
            padded(30., vec![words(80.)]),
            inner(|s| s.padding[0] = px(4.)),
            inner(|s| s.size[1] = px(50.)),
        ];
        baseline_row(|_| {}, items)
    };
    assert_cold_boxes(
        row,
        &[
            [0., 0., 320., 110.],
            [0., 0., 80., 78.],
            [0., 30., 80., 48.],
            [80., 22., 50., 88.],
            [0., 4., 10., 20.],
            [10., 8., 40., 80.],
            [130., 26., 50., 50.],
            [0., 0., 10., 20.],
            [10., 4., 40., 80.],
        ],
    );
}

#[test]
fn each_line_of_a_wrapping_row_has_its_own_baseline() {
    let row = || {
        let items = vec![
            words(200.),
            padded(9., vec![words(80.)]),
            box_of(60., 30.),
            words(200.),
        ];
        let wrapping = baseline_row(|s| s.flex_wrap = FlexWrap::Wrap, items);
        node(style(Display::Block), vec![wrapping])
    };
    assert_cold_boxes(
        row,
        &[
            [0., 0., 320., 87.],
            [0., 0., 320., 87.],
            [0., 9., 200., 16.],
            [200., 0., 80., 57.],
            [0., 9., 80., 48.],
            [0., 57., 60., 30.],
            [60., 71., 200., 16.],
        ],
    );
}
