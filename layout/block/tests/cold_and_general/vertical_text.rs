//! Vertical text in boxes of a limited height. The boxes are Chromium's and Firefox's.
use super::*;

/// Five words of 40 by 16 whose lines run down the page.
fn vertical(edit: impl Fn(&mut BoxStyle)) -> Node {
    let mut words = style(Display::Block);
    words.writing.mode = WritingMode::VerticalRl;
    edit(&mut words);
    text(words)
}

fn column() -> BoxStyle {
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    column
}

/// The box and its contents in a row, which is as wide as it needs.
fn assert_in_row(limit: impl Fn(&mut BoxStyle), of: &BoxStyle, item: Node, expected: &[[f32; 4]]) {
    let mut row = style(Display::Flex);
    row.align_items = AlignItems::FlexStart;
    let mut limited = of.clone();
    limit(&mut limited);
    let root = node(row, vec![node(limited, vec![item])]);
    let height = expected[0][3];
    let all: Vec<_> = [[0., 0., 320., height]]
        .iter()
        .chain(expected)
        .copied()
        .collect();
    assert_boxes(root, &all);
}

/// A given height or a maximum holds two words a line. A larger minimum holds three.
#[test]
fn a_limited_height_counts_the_lines_of_vertical_text() {
    for of in [column(), style(Display::Block), style(Display::Flex)] {
        let two = [[0., 0., 48., 100.]; 2];
        let three = [[0., 0., 32., 150.]; 2];
        assert_in_row(|s| s.size[1] = px(100.), &of, vertical(|_| {}), &two);
        assert_in_row(|s| s.max_size[1] = px(100.), &of, vertical(|_| {}), &two);
        let raised = |s: &mut BoxStyle| {
            s.max_size[1] = px(100.);
            s.min_size[1] = px(150.);
        };
        assert_in_row(raised, &of, vertical(|_| {}), &three);
        let below = [[0., 0., 48., 100.], [0., 15., 48., 85.]];
        let apart = || vertical(|s| s.margin[0] = px(15.));
        assert_in_row(|s| s.size[1] = px(100.), &of, apart(), &below);
        assert_in_row(|s| s.max_size[1] = px(100.), &of, apart(), &below);
    }
}

/// A block takes both margins off the room, also where they adjoin its own.
#[test]
fn margins_take_room_from_vertical_text_in_a_block() {
    let block = |top: f32, bottom: f32| {
        let mut limited = style(Display::Block);
        limited.max_size[1] = px(100.);
        let words = vertical(|s| (s.margin[0], s.margin[2]) = (px(top), px(bottom)));
        let mut page = style(Display::Block);
        page.padding[0] = px(1.);
        node(page, vec![node(limited, vec![words])])
    };
    let boxes = |height, limited: [f32; 2], text: [f32; 2]| {
        let [y, h] = limited;
        [
            [0., 0., 320., height],
            [0., y, 320., h],
            [0., 0., text[0], text[1]],
        ]
    };
    assert_boxes(block(15., 0.), &boxes(101., [16., 85.], [48., 85.]));
    assert_boxes(block(15., 15.), &boxes(101., [16., 70.], [80., 70.]));
    assert_boxes(block(120., 0.), &boxes(161., [121., 40.], [80., 40.]));
    assert_boxes(block(-60., 0.), &boxes(41., [-59., 100.], [32., 160.]));
}

/// A block of automatic height in a column does not pass the column's height on.
#[test]
fn a_block_between_keeps_vertical_text_in_one_line() {
    let boxes = [
        [0., 0., 16., 100.],
        [0., 0., 16., 200.],
        [0., 0., 16., 200.],
    ];
    let block = || node(style(Display::Block), vec![vertical(|_| {})]);
    for of in [column(), style(Display::Block)] {
        assert_in_row(|s| s.size[1] = px(100.), &of, block(), &boxes);
        assert_in_row(|s| s.max_size[1] = px(100.), &of, block(), &boxes);
    }
}

/// A maximum does not bound the rows of a grid.
#[test]
fn a_grid_with_a_maximum_keeps_vertical_text_in_one_line() {
    let boxes = [[0., 0., 16., 100.]; 2];
    let grid = style(Display::Grid);
    assert_in_row(
        |s| s.max_size[1] = px(100.),
        &grid,
        vertical(|_| {}),
        &boxes,
    );
}

/// A column measures an item without its maximum, but the text in it wraps there: the item then
/// shrinks from 80, as much as the box beside it. The boxes are Chromium's.
#[test]
fn an_item_shrinks_from_the_height_its_maximum_gives_vertical_text() {
    for display in [Display::Block, Display::Flex] {
        let mut limited = style(display);
        limited.max_size[1] = px(80.);
        limited.min_size[1] = px(0.);
        let mut beside = style(Display::Block);
        beside.size = [px(10.), px(80.)];
        let mut page = column();
        page.size[1] = px(100.);
        let items = vec![node(limited, vec![vertical(|_| {})]), node(beside, vec![])];
        assert_boxes(
            node(page, items),
            &[
                [0., 0., 320., 100.],
                [0., 0., 320., 50.],
                [0., 0., 80., 50.],
                [0., 50., 10., 50.],
            ],
        );
    }
}

/// A vertical grid is as tall as its content in a block of a limited height.
#[test]
fn a_vertical_grid_fits_its_content_to_a_limited_height() {
    for given in [true, false] {
        let mut grid = style(Display::Grid);
        grid.writing.mode = WritingMode::VerticalRl;
        let mut limited = style(Display::Block);
        let limit = if given {
            &mut limited.size
        } else {
            &mut limited.max_size
        };
        limit[1] = px(130.);
        let line = [0., 0., 200., 16.];
        assert_boxes(
            node(limited, vec![node(grid, vec![text(style(Display::Block))])]),
            &[[0., 0., 320., if given { 130. } else { 16. }], line, line],
        );
    }
}

/// A percentage maximum around vertical text gives its lines no room: the box is as wide as the
/// one line, also where the percentage limits its height. The text's own percentage counts
/// against the room that a maximum in pixels gives.
#[test]
fn percentages_and_the_room_of_vertical_text() {
    let percent = LengthValue::Percent(0.5);
    for display in [Display::Block, Display::Flex] {
        let mut limited = style(display);
        limited.max_size[1] = percent;
        let mut page = style(Display::Flex);
        page.size[1] = px(80.);
        page.align_items = AlignItems::FlexStart;
        let line = if display == Display::Flex { 40. } else { 200. };
        assert_boxes(
            node(page, vec![node(limited, vec![vertical(|_| {})])]),
            &[[0., 0., 320., 80.], [0., 0., 16., 40.], [0., 0., 16., line]],
        );
        let mut limited = style(display);
        limited.max_size[1] = px(80.);
        assert_boxes(
            node(limited, vec![vertical(|text| text.size[0] = percent)]),
            &[[0., 0., 320., 40.], [0., 0., 80., 40.]],
        );
    }
    // The percentage is of the maximum, not of the lower height that the column comes to.
    let mut limited = column();
    limited.max_size[1] = px(400.);
    limited.align_items = AlignItems::FlexStart;
    let mut page = column();
    page.align_items = AlignItems::FlexStart;
    let words = vertical(|text| text.max_size[0] = percent);
    assert_boxes(
        node(page, vec![node(limited, vec![words])]),
        &[
            [0., 0., 320., 200.],
            [0., 0., 16., 200.],
            [0., 0., 16., 200.],
        ],
    );
}

/// A percentage height of vertical text is of the maximum of the box around it, not of the height
/// that a column or a row gives that box from its content.
#[test]
fn a_percentage_of_vertical_text_is_not_of_its_own_height() {
    let half = |words: &mut BoxStyle| words.size[0] = LengthValue::Percent(0.5);
    let page = |item: Node, height, of: [f32; 2]| {
        let [width, room] = of;
        let boxes = [
            [0., 0., 320., height],
            [0., 0., width, height],
            [0., 0., 80., room],
        ];
        assert_boxes(node(column(), vec![item]), &boxes);
    };
    let limited = |limit: f32| {
        let mut limited = style(Display::Block);
        limited.max_size[1] = px(limit);
        limited
    };
    page(node(limited(50.), vec![vertical(half)]), 25., [320., 25.]);
    let mut full = limited(50.);
    full.size[1] = LengthValue::Percent(1.);
    page(node(full, vec![vertical(half)]), 25., [320., 25.]);
    let mut grows = limited(50.);
    grows.flex_grow = 1.;
    page(node(grows, vec![vertical(half)]), 25., [320., 25.]);
    let no_more = |words: &mut BoxStyle| words.max_size[0] = LengthValue::Percent(0.5);
    page(
        node(limited(100.), vec![vertical(no_more)]),
        50.,
        [320., 50.],
    );

    // A row that a column gives a height does not pass it on.
    let mut row = style(Display::Flex);
    row.align_items = AlignItems::FlexStart;
    let mut tall = style(Display::Block);
    tall.size = [px(10.), px(60.)];
    let items = vec![node(limited(50.), vec![vertical(half)]), node(tall, vec![])];
    assert_boxes(
        node(column(), vec![node(row, items)]),
        &[
            [0., 0., 320., 60.],
            [0., 0., 320., 60.],
            [0., 0., 80., 25.],
            [0., 0., 80., 25.],
            [80., 0., 10., 60.],
        ],
    );
}

/// Chromium's widths. The basis of vertical text decides how wide its row is, and not
/// `width`, as with horizontal text.
#[test]
fn a_row_is_as_wide_as_the_basis_of_its_vertical_text() {
    let none = LengthValue::Auto;
    let cases = [
        (30., 0., [none, none], [0., 1.], 16.),
        (30., 20., [none, none], [0., 1.], 20.),
        (30., 40., [none, none], [0., 1.], 30.),
        (30., 20., [none, none], [1., 1.], 30.),
        (30., 20., [none, none], [0., 0.], 20.),
        (30., 40., [none, none], [0., 0.], 40.),
        (10., 0., [none, none], [0., 1.], 10.),
        (30., 0., [px(0.), none], [0., 1.], 0.),
        (30., 0., [px(25.), none], [0., 1.], 25.),
        (30., 20., [none, px(12.)], [0., 1.], 12.),
    ];
    for display in [Display::Flex, Display::Grid] {
        for (width, basis, [min, max], [grow, shrink], expected) in cases {
            let mut outer = style(display);
            outer.grid_container.justify_items = GridAlignment::Standard(AlignSelf::Start);
            let mut s = style(Display::Block);
            s.writing.mode = WritingMode::VerticalRl;
            s.size[1] = px(width);
            s.min_size[1] = min;
            s.max_size[1] = max;
            s.flex_basis = px(basis);
            (s.flex_grow, s.flex_shrink) = (grow, shrink);
            let root = node(outer, vec![node(style(Display::Flex), vec![text(s)])]);
            for tree in [
                solve(&root, u32::MAX),
                solve(&root, 1),
                solve_in_turn(&root),
            ] {
                let widths = boxes(&tree)[1..].iter().map(|b| b[2]).collect::<Vec<_>>();
                assert_eq!(widths, [expected; 2], "{width} {basis} {min:?} {max:?}");
            }
        }
    }
}

/// The boxes of Chromium, and of Firefox where no maximum is smaller than the height. A column
/// shrinks an item to its content's minimum. Vertical text in it takes the item's height as room
/// for its lines and as the basis of percentages for that minimum too.
#[test]
fn a_height_holds_vertical_text_while_its_minimum_is_measured() {
    let start = |mut s: BoxStyle| {
        s.align_items = AlignItems::FlexStart;
        s
    };
    let block = style(Display::Block);
    for of in [block, start(style(Display::Flex)), start(column())] {
        for (max, padding, limit, [item, width, height]) in [
            (None, 0., None, [120., 32., 120.]),
            (None, 0., Some(0), [60., 80., 30.]),
            (None, 0., Some(1), [60., 80., 30.]),
            (None, 10., None, [130., 32., 120.]),
            (None, 10., Some(0), [70., 80., 30.]),
            (Some(90.), 0., None, [90., 48., 90.]),
            (Some(90.), 0., Some(0), [45., 80., 22.5]),
        ] {
            let mut outer = column();
            outer.max_size[1] = px(30.);
            let mut s = of.clone();
            s.size[1] = px(120.);
            s.max_size[1] = max.map_or(LengthValue::Auto, px);
            s.padding[0] = px(padding);
            let half = LengthValue::Percent(0.5);
            let words = vertical(|s| match limit {
                Some(0) => s.max_size[0] = half,
                Some(_) => s.size[0] = half,
                None => {}
            });
            let boxes = [
                [0., 0., 320., 30.],
                [0., 0., 320., item],
                [0., padding, width, height],
            ];
            let root = node(outer, vec![node(s, vec![words])]);
            assert_boxes(root, &boxes);
        }
        // A percentage height holds no text for the minimum, so this item does not shrink.
        let mut outer = column();
        outer.size[1] = px(100.);
        let mut s = of.clone();
        s.size[1] = LengthValue::Percent(2.);
        let words = vertical(|s| s.size[0] = LengthValue::Percent(0.5));
        let boxes = [
            [0., 0., 320., 100.],
            [0., 0., 320., 200.],
            [0., 0., 48., 100.],
        ];
        assert_boxes(node(outer, vec![node(s, vec![words])]), &boxes);
    }
}

/// The rows of a grid of at most 80px shrink from the 200px of a line of vertical text to the
/// maximum, also where the text is in an item, whose width then follows the height. The boxes are
/// Chromium's.
#[test]
fn a_grid_at_its_maximum_wraps_vertical_text_in_its_items() {
    for (display, width) in [
        (Display::Block, 48.),
        (Display::Flex, 48.),
        (Display::Grid, 320.),
    ] {
        for in_column in [false, true] {
            let mut item = style(display);
            item.min_size[1] = px(60.);
            let mut grid = style(Display::Grid);
            grid.max_size[1] = px(80.);
            let root = node(grid, vec![node(item, vec![vertical(|_| {})])]);
            let boxes = [
                [0., 0., 320., 80.],
                [0., 0., 320., 80.],
                [0., 0., width, 80.],
            ];
            if in_column {
                let all = [&boxes[..1], &boxes].concat();
                assert_boxes(node(column(), vec![root]), &all);
            } else {
                assert_boxes(root, &boxes);
            }
        }
    }
}

/// A percentage can make an item lower than what is in it. Its text wraps in that height, whether
/// the grid has a maximum, a height or neither. The boxes are Chromium's.
#[test]
fn a_percentage_height_wraps_vertical_text_in_an_item() {
    let (auto, half) = (LengthValue::Auto, LengthValue::Percent(0.5));
    let halves: [[LengthValue; 3]; 2] = [[half, auto, auto], [auto, auto, half]];
    let least = [[auto, half, auto]];
    let tall = [[auto; 3], [auto, auto, px(300.)]];
    let cases = tall.map(|grid| (grid, 200., &halves[..]));
    for (heights, height, items) in
        cases
            .into_iter()
            .chain([([px(100.), auto, auto], 100., &least[..])])
    {
        let mut grid = style(Display::Grid);
        [grid.size[1], grid.min_size[1], grid.max_size[1]] = heights;
        grid.grid.columns = vec![GridTrackSize::Fr(1.), GridTrackSize::Auto];
        for sizes in items {
            let mut item = style(Display::Block);
            [item.size[1], item.min_size[1], item.max_size[1]] = *sizes;
            let empty = node(style(Display::Block), vec![]);
            let words = node(item, vec![vertical(|_| {})]);
            let page = node(column(), vec![node(grid.clone(), vec![empty, words])]);
            let boxes = [
                [0., 0., 320., height],
                [0., 0., 320., height],
                [0., 0., 272., height],
                [272., 0., 48., 100.],
                [0., 0., 48., 100.],
            ];
            assert_boxes(page, &boxes);
        }
    }
}
