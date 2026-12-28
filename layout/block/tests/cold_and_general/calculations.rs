//! Sums of a length and a percentage, against the browsers' boxes.
use super::*;

/// `calc(30px - 10%)` is -2px in a box 320px wide, and as a padding it is zero. The numbers are
/// Chromium's and Firefox's.
#[test]
fn a_calculated_padding_below_zero_is_zero() {
    let below = calculations(&mut CalcTable::default())[1];
    let padded = |display| {
        let mut padded = style(display);
        padded.padding = [below; 4];
        padded
    };
    for display in [
        Display::Block,
        Display::FlowRoot,
        Display::Flex,
        Display::Grid,
        Display::GridLanes,
    ] {
        let mut inside = padded(display);
        inside.size[1] = px(10.);
        assert_boxes(
            node(
                padded(Display::Block),
                vec![node(inside, vec![]), text(padded(Display::Block))],
            ),
            &[
                [0., 0., 320., 26.],
                [0., 0., 320., 10.],
                [0., 10., 320., 16.],
            ],
        );
    }
}

/// A calculated margin counts with its pixels in the least width of a column. The numbers are
/// Chromium's and Firefox's.
#[test]
fn a_calculated_margin_keeps_its_pixels_in_a_columns_minimum() {
    let mut grid = style(Display::Grid);
    grid.grid.columns = vec![
        GridTrackSize::Fr(1.),
        GridTrackSize::Length(px(56.)),
        GridTrackSize::Length(px(59.)),
        GridTrackSize::Fr(2.),
    ];
    let mut pushed = style(Display::Block);
    pushed.margin[3] = calculations(&mut CalcTable::default())[1];
    assert_boxes(
        node(style(Display::Flex), vec![node(grid, vec![text(pushed)])]),
        &[
            [0., 0., 320., 80.],
            [0., 0., 320., 80.],
            [23., 0., 47., 80.],
        ],
    );
}

/// `min-width: calc(30px - 10%)` asks a container for 30px, and is less in it. The item is
/// then as wide as this lower minimum or its content. The numbers are Chromium's.
#[test]
fn a_calculated_minimum_is_lower_than_what_it_asks_of_its_container() {
    let item = || {
        let mut item = style(Display::Flex);
        item.min_size[0] = calculations(&mut CalcTable::default())[1];
        item.align_self = AlignSelf::FlexStart;
        let mut inside = style(Display::Block);
        inside.size = [px(10.), px(5.)];
        node(item, vec![node(inside, vec![])])
    };
    let column = |align_items, child| {
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.align_items = align_items;
        node(column, vec![child])
    };
    assert_boxes(
        column(AlignItems::Center, column(AlignItems::Normal, item())),
        &[
            [0., 0., 320., 5.],
            [145., 0., 30., 5.],
            [0., 0., 27., 5.],
            [0., 0., 10., 5.],
        ],
    );
    assert_boxes(
        node(style(Display::Flex), vec![item()]),
        &[[0., 0., 320., 5.], [0., 0., 10., 5.], [0., 0., 10., 5.]],
    );
}
