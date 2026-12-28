//! Rows whose items are blocks of automatic width. The boxes are Chromium's.
use super::implicit_column::{assert_cold_with_flex, box_of};
use super::*;

fn row(items: Vec<Node>) -> Node {
    node(style(Display::Flex), items)
}

fn block(edit: impl Fn(&mut BoxStyle), children: Vec<Node>) -> Node {
    let mut item = style(Display::Block);
    edit(&mut item);
    node(item, children)
}

/// Boxes 50 wide and 20 high in lines.
fn tiles(count: usize) -> Node {
    let mut lines = style(Display::Flex);
    lines.flex_wrap = FlexWrap::Wrap;
    let tile = || {
        let mut tile = box_of(50., 20.);
        tile.0.flex_shrink = 0.;
        tile
    };
    node(lines, (0..count).map(|_| tile()).collect())
}

fn part(percent: f32, height: f32) -> Node {
    let mut part = box_of(0., height);
    part.0.size[0] = LengthValue::Percent(percent);
    part
}

fn assert_cold_boxes(root: impl Fn() -> Node, expected: &[[f32; 4]]) {
    assert_cold_with_flex(&root());
    assert_boxes(root(), expected);
}

#[test]
fn an_item_is_as_wide_as_its_content() {
    let root = || {
        let padded = |s: &mut BoxStyle| s.padding = [px(4.); 4];
        row(vec![
            block(|_| {}, vec![box_of(100., 10.), part(0.5, 20.)]),
            block(padded, vec![box_of(32., 32.)]),
        ])
    };
    assert_cold_boxes(
        root,
        &[
            [0., 0., 320., 40.],
            [0., 0., 100., 40.],
            [0., 0., 100., 10.],
            [0., 10., 50., 20.],
            [100., 0., 40., 40.],
            [4., 4., 32., 32.],
        ],
    );
}

#[test]
fn items_shrink_from_the_width_of_their_content() {
    let root = || {
        let apart = |s: &mut BoxStyle| s.margin[3] = px(10.);
        row(vec![
            block(|_| {}, vec![tiles(5)]),
            block(apart, vec![tiles(3), part(0.25, 5.)]),
        ])
    };
    assert_cold_boxes(
        root,
        &[
            [0., 0., 320., 45.],
            [0., 0., 193.75, 45.],
            [0., 0., 193.75, 40.],
            [0., 0., 50., 20.],
            [50., 0., 50., 20.],
            [100., 0., 50., 20.],
            [0., 20., 50., 20.],
            [50., 20., 50., 20.],
            [203.75, 0., 116.25, 45.],
            [0., 0., 116.25, 40.],
            [0., 0., 50., 20.],
            [50., 0., 50., 20.],
            [0., 20., 50., 20.],
            [0., 40., 29.0625, 5.],
        ],
    );
}

#[test]
fn an_item_keeps_to_its_minimum_and_maximum() {
    let root = || {
        let mut root = row(vec![
            block(|s| s.max_size[0] = px(200.), vec![tiles(5)]),
            block(|s| s.min_size[0] = px(70.), vec![part(0.5, 20.)]),
        ]);
        root.0.align_items = AlignItems::FlexStart;
        root
    };
    assert_cold_boxes(
        root,
        &[
            [0., 0., 320., 40.],
            [0., 0., 200., 40.],
            [0., 0., 200., 40.],
            [0., 0., 50., 20.],
            [50., 0., 50., 20.],
            [100., 0., 50., 20.],
            [150., 0., 50., 20.],
            [0., 20., 50., 20.],
            [200., 0., 70., 20.],
            [0., 0., 35., 20.],
        ],
    );
}
