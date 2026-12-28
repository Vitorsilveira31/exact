//! Percentages of a height inside an item of a row or a child of a block. They refer to that box,
//! so they read no height that the columns around the row or the block are given. Nor does the
//! height of an item whose flex basis stands in for it.
use super::*;

const HALF: LengthValue = LengthValue::Percent(0.5);
const FULL: LengthValue = LengthValue::Percent(1.);

fn fixed(width: f32, height: f32) -> Node {
    node(sized(px(width), px(height)), vec![])
}

/// A page of a height or of none, and `depth` columns around `inside`.
fn page(inside: Node, depth: usize, height: LengthValue) -> Node {
    let mut page = wide_column(300.);
    page.size[1] = height;
    let around = |inside, _| node(column(), vec![inside]);
    node(page, vec![(0..depth).fold(inside, around)])
}

/// `around` with an item of 60px beside one that holds `part` with a box of 10px in it.
fn beside_60(around: BoxStyle, part: BoxStyle) -> Node {
    let item = node(
        style(Display::Block),
        vec![node(part, vec![fixed(20., 10.)])],
    );
    node(around, vec![item, fixed(20., 60.)])
}

/// A column with an item of `flex: 1` and `height: 100%`, in a row beside a box of 60px.
fn grower_in_a_row() -> Node {
    let item = node(column(), vec![node(grower(), vec![fixed(20., 10.)])]);
    node(style(Display::Flex), vec![item, fixed(20., 60.)])
}

fn grower() -> BoxStyle {
    let mut grower = column();
    grower.size = [px(20.), FULL];
    grower.flex_basis = LengthValue::Percent(0.);
    grower.flex_grow = 1.;
    grower
}

fn row_of(edit: fn(&mut BoxStyle)) -> BoxStyle {
    let mut row = style(Display::Flex);
    edit(&mut row);
    row
}

/// Each further column around the row costs what it does where nothing in the row has a
/// percentage: the row is not laid out again once a column's height is given.
#[test]
fn a_percentage_in_a_row_keeps_the_layouts_of_the_columns_around_it() {
    let added = |inside: &dyn Fn(LengthValue) -> Node, height| {
        let work = |depth| assert_fresh(page(inside(height), depth, px(30.)), &[])[0][0];
        [2, 3, 4].map(|depth| work(depth + 1) - work(depth))
    };
    let half_in =
        |around: BoxStyle| move |height| beside_60(around.clone(), sized(px(20.), height));
    let rows: [fn(&mut BoxStyle); 3] = [
        |_| {},
        |s| s.align_items = AlignItems::Center,
        |s| s.flex_wrap = FlexWrap::Wrap,
    ];
    for around in rows.map(row_of).into_iter().chain([style(Display::Block)]) {
        let inside = half_in(around);
        assert_eq!(added(&inside, HALF), added(&inside, LengthValue::Auto));
    }
    // The height of the columns reaches no ratio in a wrapping row or in a block.
    let least = |mut row: Node, height| {
        row.2[0].2[0].0.min_size[1] = height;
        row
    };
    let wrapping = |height| least(ratio_in(wrapping_row()), height);
    let in_a_block = |height| {
        let row = least(ratio_in(style(Display::Flex)), height);
        node(style(Display::Block), vec![row])
    };
    for inside in [&wrapping as &dyn Fn(_) -> _, &in_a_block] {
        assert_eq!(added(inside, FULL), added(inside, LengthValue::Auto));
    }
    // A basis stands in for the height of the item, whatever that is.
    let growing = |height| {
        let mut row = grower_in_a_row();
        row.2[0].2[0].0.size[1] = height;
        node(column(), vec![row])
    };
    let in_a_column = |height| {
        let mut item = grower();
        item.size[1] = height;
        beside_60_in_a_column(item)
    };
    let in_a_grower = |height| {
        let mut outer = grower();
        outer.size[1] = height;
        let mut inside = beside_60_in_a_column(grower());
        inside.0 = outer;
        node(column(), vec![inside])
    };
    for height in [FULL, HALF, px(10.)] {
        assert_eq!(
            added(&in_a_grower, height),
            added(&in_a_grower, LengthValue::Auto)
        );
        assert_eq!(added(&growing, height), added(&growing, LengthValue::Auto));
        assert_eq!(
            added(&in_a_column, height),
            added(&in_a_column, LengthValue::Auto)
        );
    }
}

/// `item` around a box of 10px, and a box of 60px, in a column.
fn beside_60_in_a_column(item: BoxStyle) -> Node {
    node(
        column(),
        vec![node(item, vec![fixed(20., 10.)]), fixed(20., 60.)],
    )
}

/// The other lengths of an item of `flex: 1` and `height: 100%` do read the height of the column.
/// The top and the height of the item, in 64ths of a pixel, are those of Chromium and Firefox:
/// first where the page has no height, then where it has one.
#[test]
fn the_other_lengths_of_a_growing_item_read_its_column() {
    let cases: [(fn(&mut BoxStyle), [[i32; 2]; 2]); 5] = [
        (|_| {}, [[0, 640], [0, 640]]),
        (|s| s.min_size[1] = FULL, [[0, 640], [0, 4480]]),
        (|s| s.min_size[1] = HALF, [[0, 640], [0, 2240]]),
        (
            |s| {
                s.min_size[1] = px(0.);
                s.max_size[1] = LengthValue::Percent(0.05);
            },
            [[0, 640], [0, 224]],
        ),
        (
            |s| {
                s.position = Position::Relative;
                s.inset[0] = HALF;
            },
            [[0, 640], [2240, 640]],
        ),
    ];
    for (edit, [without, with]) in cases {
        let mut item = grower();
        edit(&mut item);
        for (height, expected) in [
            (LengthValue::Auto, without),
            (px(30.), with),
            (px(200.), with),
        ] {
            let page = page(beside_60_in_a_column(item.clone()), 2, height);
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let first = turns(&ConstraintSpace::default(), &page, &[], how).0;
                let (_, at, size, _) = &first[0][4];
                assert_eq!([at.y.raw(), size.height.raw()], expected);
            }
            assert_fresh(page.clone(), &[Edit::Style(4, grower())]);
            let plain = beside_60_in_a_column(grower());
            assert_fresh(
                self::page(plain, 2, height),
                &[Edit::Style(4, item.clone())],
            );
        }
    }
}

/// A column that is cut off below its content is not as tall as that: the basis of its item is its
/// content's height, or zero once the column's height is given. The heights are those of Chromium
/// and Firefox.
#[test]
fn a_growing_item_reads_a_column_cut_off_below_its_content() {
    let mut item = grower();
    item.min_size[1] = px(0.);
    let inside = |around: BoxStyle| {
        let items = vec![node(item.clone(), vec![fixed(20., 40.)]), fixed(20., 10.)];
        node(around, items)
    };
    // A basis in pixels gives the column a definite height in any page.
    let bases = [
        (LengthValue::Auto, 16),
        (LengthValue::Percent(0.), 16),
        (px(0.), 10),
    ];
    for (basis, without) in bases {
        let mut open = column();
        open.flex_basis = basis;
        let mut held = open.clone();
        held.max_size[1] = px(20.);
        for (height, expected) in [(LengthValue::Auto, without), (px(30.), 10), (px(200.), 10)] {
            let cut = page(inside(held.clone()), 2, height);
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let first = turns(&ConstraintSpace::default(), &cut, &[], how).0;
                assert_eq!(first[0][4].2.height, units(expected));
            }
            for depth in 1..=3 {
                let page = page(inside(open.clone()), depth, height);
                assert_fresh(page, &[Edit::Style(depth + 1, held.clone())]);
            }
        }
    }
}

/// The heights are those of Chromium and Firefox, for every height of the page.
#[test]
fn a_percentage_in_a_row_follows_its_item() {
    let half = || sized(px(20.), HALF);
    let pages = [
        (beside_60(style(Display::Flex), half()), [60, 30]),
        (
            beside_60(row_of(|s| s.align_items = AlignItems::Center), half()),
            [10, 10],
        ),
        (
            beside_60(row_of(|s| s.flex_wrap = FlexWrap::Wrap), half()),
            [60, 30],
        ),
        (beside_60(style(Display::Block), half()), [10, 10]),
        (grower_in_a_row(), [60, 60]),
    ];
    for (inside, heights) in pages {
        for height in [LengthValue::Auto, px(30.), px(200.)] {
            let page = page(inside.clone(), 2, height);
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let first = turns(&ConstraintSpace::default(), &page, &[], how).0;
                assert_eq!([4, 5].map(|at| first[0][at].2.height), heights.map(units));
            }
            // The page, two columns and the row come before the item and the box in it.
            let edits = [
                Edit::Style(7, sized(px(20.), px(90.))),
                Edit::Style(0, wide_column(200.)),
                Edit::Style(6, sized(px(20.), px(35.))),
                Edit::Style(7, sized(px(20.), px(5.))),
            ];
            assert_fresh(page, &edits);
        }
    }
}

/// `row` around an item with a box of `min-height: 100%` and a ratio, beside a box of 60px.
fn ratio_in(row: BoxStyle) -> Node {
    let mut tile = style(Display::Block);
    tile.min_size[1] = FULL;
    tile.aspect_ratio = Some(AspectRatio::new(2., 1.));
    let item = node(style(Display::Block), vec![node(tile, vec![])]);
    node(row, vec![item, fixed(20., 60.)])
}

fn wrapping_row() -> BoxStyle {
    row_of(|s| s.flex_wrap = FlexWrap::Wrap)
}

/// A box with a ratio is as wide as its height makes it, and its item then too: Chromium's item is
/// 120px wide once a column around it has a height, and has no width before. In Chromium and
/// Firefox it never has one where the row wraps, or where a block is around the row.
#[test]
fn a_height_reaches_a_ratio_in_a_row() {
    for height in [LengthValue::Auto, px(30.), px(200.)] {
        let given = if height.is_auto() { 0 } else { 120 };
        let row = || ratio_in(style(Display::Flex));
        for (inside, item, width) in [
            (row(), 4, given),
            (ratio_in(wrapping_row()), 4, 0),
            (node(style(Display::Block), vec![row()]), 5, 0),
            (node(style(Display::Flex), vec![row()]), 5, 120),
        ] {
            let page = page(inside, 2, height);
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let first = turns(&ConstraintSpace::default(), &page, &[], how).0;
                assert_eq!(first[0][item].2.width, units(width));
            }
        }
    }
}

/// `flex-wrap` has no effect in a grid (CSS Flexbox 1 §5.2): it gives an item that it stretches the
/// height of the row, and a ratio the item's width.
#[test]
fn a_grid_ignores_the_wrapping_of_a_row() {
    for height in [LengthValue::Auto, px(30.), px(200.)] {
        let boxes = |flex_wrap, how| {
            let mut grid = style(Display::Grid);
            grid.flex_wrap = flex_wrap;
            let mut tile = style(Display::Block);
            tile.aspect_ratio = Some(AspectRatio::new(2., 1.));
            tile.align_self = AlignSelf::Stretch;
            tile.grid_item.justify_self = GridAlignment::Standard(AlignSelf::Start);
            let grid = node(grid, vec![node(tile, vec![])]);
            let row = node(style(Display::Flex), vec![grid, fixed(20., 60.)]);
            let page = page(row, 2, height);
            turns(&ConstraintSpace::default(), &page, &[], how).0
        };
        let expected = boxes(FlexWrap::Nowrap, Lay::FreshInSteps);
        for how in [Lay::Fresh, Lay::FreshInSteps] {
            assert_eq!(boxes(FlexWrap::Wrap, how), expected);
        }
    }
}

/// The columns kept the layout they had at their content's height. An edit that changes the size of
/// no box around it takes away what kept a percentage from reading a height, and the edited layout
/// has to follow. A ratio elsewhere in a column hides that one more box has one.
#[test]
fn an_edit_lets_a_percentage_in_a_row_read_the_columns() {
    let ratio = |mut s: BoxStyle| {
        s.aspect_ratio = Some(AspectRatio::new(2., 1.));
        s
    };
    let half = || sized(px(20.), HALF);
    let least = |display| {
        let mut least = style(display);
        least.min_size[1] = FULL;
        least
    };
    let alone = |display| {
        let mut inside = beside_60(style(display), half());
        inside.2.pop();
        inside
    };
    let mut least_half = grower();
    least_half.min_size[1] = HALF;
    let mut wrapping = column();
    wrapping.size[1] = HALF;
    let mut wraps = wrapping.clone();
    wraps.flex_wrap = FlexWrap::Wrap;
    let tile = |edited: bool| {
        let tile = style(Display::Block);
        node(if edited { ratio(tile) } else { tile }, vec![])
    };
    let in_a_tile_row = |edited| {
        let item = node(least(Display::Flex), vec![tile(edited)]);
        let item = node(style(Display::Block), vec![item]);
        node(style(Display::Flex), vec![item, fixed(20., 60.)])
    };
    let in_a_block = || node(style(Display::Block), vec![ratio_in(style(Display::Flex))]);
    let mut empty = beside_60(style(Display::Flex), least(Display::Block));
    empty.2[0].2[0].2.clear();
    // Each case with the place of the edited box in it, in tree order.
    let cases = [
        // The row or the block becomes a column.
        (alone(Display::Flex), 0, column()),
        (alone(Display::Block), 0, column()),
        (beside_60(style(Display::Flex), half()), 0, column()),
        (beside_60(style(Display::Block), half()), 0, column()),
        // The width of a box begins to follow its height.
        (empty, 2, ratio(least(Display::Block))),
        (in_a_tile_row(false), 3, ratio(style(Display::Block))),
        // The row or the block begins to give its height to a box with a ratio.
        (ratio_in(wrapping_row()), 0, style(Display::Flex)),
        (in_a_block(), 0, style(Display::Flex)),
        (in_a_block(), 0, column()),
        (beside_60(style(Display::Flex), wrapping), 2, wraps),
        // The basis no longer stands in for all that reads the height, or for the height.
        (grower_in_a_row(), 2, least_half),
        (grower_in_a_row(), 0, column()),
        (grower_in_a_row(), 2, sized(px(20.), FULL)),
    ];
    let mut tall = wide_column(300.);
    tall.size[1] = px(130.);
    let resize = Edit::Style(0, tall.clone());
    tall.size[1] = px(90.);
    let again = Edit::Style(0, tall);
    for (inside, at, edited) in cases {
        for (depth, height) in [2, 3, 4]
            .into_iter()
            .flat_map(|depth| [LengthValue::Auto, px(30.), px(200.)].map(|h| (depth, h)))
        {
            let mut other = sized(px(20.), px(10.));
            other.aspect_ratio = Some(AspectRatio::new(2., 1.));
            let beside = node(column(), vec![inside.clone(), node(other, vec![])]);
            for (inside, more) in [(inside.clone(), 0), (beside, 1)] {
                let page = page(inside, depth, height);
                let edit = Edit::Style(depth + 1 + more + at, edited.clone());
                assert_fresh(page.clone(), &[edit.clone()]);
                assert_fresh(page.clone(), &[resize.clone(), edit.clone()]);
                let turns = [resize.clone(), edit.clone(), again.clone(), resize.clone()];
                assert_fresh(page.clone(), &turns);
                assert_fresh(page, &[edit, resize.clone()]);
            }
        }
    }
}

/// Where a growing item has a ratio, its height counts once the column's is given: Chromium's item
/// is 15px high before, and 17px after.
#[test]
fn the_height_of_a_growing_item_with_a_ratio_reads_its_column() {
    for (height, expected) in [(LengthValue::Auto, 15), (px(30.), 17), (px(200.), 17)] {
        let mut item = grower();
        item.display = Display::Block;
        item.padding[2] = px(5.);
        item.aspect_ratio = Some(AspectRatio::new(2., 1.));
        let page = page(
            node(column(), vec![node(item, vec![fixed(20., 12.)])]),
            2,
            height,
        );
        for how in [Lay::Fresh, Lay::FreshInSteps] {
            let first = turns(&ConstraintSpace::default(), &page, &[], how).0;
            assert_eq!(first[0][4].2.height, units(expected));
        }
    }
}
