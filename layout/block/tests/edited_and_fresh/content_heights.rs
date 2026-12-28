//! Items that a column gives their content height, before it knows its own or once it does.
use super::*;

fn fixed(width: f32, height: f32) -> Node {
    node(sized(px(width), px(height)), vec![])
}

/// A page of a height or of none around `depth` columns around `inside`.
fn page(inside: Node, depth: usize, height: LengthValue) -> Node {
    let around = |inside, _| node(column(), vec![inside]);
    let mut page = wide_column(300.);
    page.size[1] = height;
    node(page, vec![(0..depth).fold(inside, around)])
}

/// A grid of boxes of 60px and 20px and an image, whose width the grid's could follow, and so a
/// height. With `spans`, the first box spans two rows, and only the general solver lays out the
/// grid.
fn grid_around_an_image(spans: bool, edit: fn(&mut BoxStyle)) -> Node {
    let mut grid = style(Display::Grid);
    let length = |width| GridTrackSize::Length(px(width));
    grid.grid.columns = [length(100.), length(100.)].into_iter().collect();
    grid.align_self = AlignSelf::FlexStart;
    edit(&mut grid);
    let mut tall = fixed(40., 60.);
    if spans {
        tall.0.grid_item.placement = [[1, 2], [1, 3]].map(|lines| lines.map(GridLine::Line));
    }
    let mut image = style(Display::Block);
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let image = Node(image, images::loaded(40, 20), vec![]);
    let more = [fixed(30., 20.), image, fixed(10., 10.), fixed(20., 20.)];
    node(grid, [vec![tall], more.into()].concat())
}

/// What each further column around the grid adds to the work of a first layout.
fn added(height: LengthValue, edit: fn(&mut BoxStyle)) -> [u32; 3] {
    let first = |depth| {
        let page = page(grid_around_an_image(true, edit), depth, height);
        assert_fresh(page, &[])[0][0]
    };
    [3, 4, 5].map(|depth| first(depth + 1) - first(depth))
}

/// A column of no height of its own gives a grid the height that its rows add up to. They are the
/// same once that height is definite, so no column around the grid is laid out for it once more.
#[test]
fn a_grid_as_high_as_its_rows_keeps_the_layouts_of_the_columns_around_it() {
    let of_a_width = added(LengthValue::Auto, |s| s.size[0] = px(200.));
    assert_eq!(added(LengthValue::Auto, |_| {}), of_a_width);
}

/// A height widens a stretched image, but not a grid that a column has given its width: the grid
/// keeps its layout, as one of a width of its own does.
#[test]
fn a_grid_stretched_by_a_column_is_laid_out_once() {
    let work = |spans, depth, edit| {
        let page = page(grid_around_an_image(spans, edit), depth, px(30.));
        assert_fresh(page, &[])[0][0]
    };
    for (spans, depth) in [(true, 0), (true, 2), (false, 0), (false, 2)] {
        let of_a_width = work(spans, depth, |s| {
            s.align_items = AlignItems::Stretch;
            s.size[0] = px(200.);
        });
        let stretched = work(spans, depth, |s| {
            s.align_items = AlignItems::Stretch;
            s.align_self = AlignSelf::Stretch;
        });
        assert_eq!(stretched, of_a_width);
    }
}

/// Here the rows share more height than they need, or have less, or read it. An edit of one row
/// changes the height, and a limit can then begin or cease to hold.
#[test]
fn a_grid_held_at_another_height_than_its_rows_follows_them() {
    let near: [fn(&mut BoxStyle); 12] = [
        |_| {},
        |s| s.align_self = AlignSelf::Stretch,
        |s| s.max_size[1] = px(40.),
        |s| s.max_size[1] = px(60.),
        |s| s.min_size[1] = px(60.),
        |s| s.min_size[1] = px(100.),
        |s| {
            s.min_size[1] = px(100.);
            s.align_content = AlignContent::Stretch;
        },
        |s| {
            s.min_size[1] = px(100.);
            s.align_content = AlignContent::SpaceBetween;
        },
        |s| s.grid.rows = [1., 2.].map(GridTrackSize::Fr).into_iter().collect(),
        |s| s.grid.rows = [0.25].map(GridTrackSize::Fr).into_iter().collect(),
        |s| {
            let half = GridTrackSize::Length(LengthValue::Percent(0.5));
            s.grid.rows = [half].into_iter().collect();
        },
        |s| s.align_items = AlignItems::Baseline,
    ];
    for (edit, spans) in near.iter().flat_map(|&edit| [(edit, true), (edit, false)]) {
        for height in [LengthValue::Auto, px(30.), px(200.)] {
            // The page, two columns and the grid come before its items.
            let edits = [
                Edit::Style(5, sized(px(30.), px(50.))),
                Edit::Style(5, sized(px(30.), px(5.))),
                Edit::Style(0, wide_column(200.)),
                Edit::Style(5, sized(px(30.), px(20.))),
            ];
            assert_fresh(page(grid_around_an_image(spans, edit), 2, height), &edits);
        }
    }
}

/// A box in a row that the general solver lays out is as high as its content whichever way it says
/// so, and the height the columns around the row are given does not reach it.
#[test]
fn a_box_of_a_keyword_height_keeps_the_layouts_of_the_columns_around_it() {
    use SizeKeyword::{FitContent, MaxContent, MinContent};
    let work = |depth, edit: &dyn Fn(&mut BoxStyle)| {
        let mut card = style(Display::Block);
        edit(&mut card);
        let row = BoxStyle {
            align_items: AlignItems::LastBaseline,
            ..style(Display::Flex)
        };
        let row = node(
            row,
            vec![node(card, vec![fixed(20., 60.)]), fixed(20., 10.)],
        );
        let mut narrow = wide_column(290.);
        narrow.size[1] = px(30.);
        let [whole, _] = assert_fresh(page(row, depth, px(30.)), &[Edit::Style(0, narrow)]);
        [whole[0], whole[1]]
    };
    // What each further column adds to the first layout and to the resize.
    let added = |edit: &dyn Fn(&mut BoxStyle)| {
        [3, 4].map(|depth| {
            let [more, less] = [depth + 1, depth].map(|depth| work(depth, edit));
            [0, 1].map(|turn| more[turn] - less[turn])
        })
    };
    let automatic = added(&|_| {});
    for word in [FitContent, MaxContent, MinContent].map(LengthValue::Keyword) {
        assert_eq!(added(&|s| s.size[1] = word), automatic);
        assert_eq!(added(&|s| s.min_size[1] = word), automatic);
        assert_eq!(added(&|s| s.max_size[1] = word), automatic);
    }
}

/// Half of a keyword height is as much as its content takes, and half of a height that is held by
/// a keyword is half of the row's. The heights of the card and of that half are those of Chromium
/// and Firefox, for every height of the page.
#[test]
fn a_percentage_of_a_keyword_height_follows_the_content() {
    let word = LengthValue::Keyword(SizeKeyword::FitContent);
    let high = |height| sized(LengthValue::Auto, height);
    let mut held = style(Display::Block);
    held.max_size[1] = word;
    let cards = [
        (high(word), LengthValue::Auto, [70, 10]),
        (high(word), px(100.), [70, 10]),
        (held.clone(), LengthValue::Auto, [90, 45]),
        (high(LengthValue::Percent(1.)), LengthValue::Auto, [90, 45]),
    ];
    for ((mut card, row, heights), height) in (cards.iter().cloned())
        .flat_map(|c| [LengthValue::Auto, px(30.), px(200.)].map(|h| (c.clone(), h)))
    {
        let mut grid = grid_around_an_image(true, |_| {}).0;
        grid.size = [px(200.), row];
        let place = [[1, 2], [1, 3]].map(|lines| lines.map(GridLine::Line));
        card.grid_item.placement = place;
        let half = node(
            sized(px(20.), LengthValue::Percent(0.5)),
            vec![fixed(20., 10.)],
        );
        let card = node(card, vec![half, fixed(20., 60.)]);
        let page = page(node(grid, vec![card, fixed(30., 90.)]), 2, height);
        for how in [Lay::Fresh, Lay::FreshInSteps] {
            let first = turns(&ConstraintSpace::default(), &page, &[], how).0;
            assert_eq!([4, 5].map(|at| first[0][at].2.height), heights.map(units));
        }
        // The page, two columns, the grid and the card come before the half.
        let placed = |mut s: BoxStyle| {
            s.grid_item.placement = place;
            Edit::Style(4, s)
        };
        let edits = [
            Edit::Style(8, sized(px(30.), px(130.))),
            placed(high(LengthValue::Percent(1.))),
            placed(high(word)),
            Edit::Style(8, sized(px(30.), px(20.))),
            placed(held.clone()),
            Edit::Style(0, wide_column(200.)),
            placed(high(LengthValue::Auto)),
        ];
        assert_fresh(page, &edits);
    }
}

/// The flex basis of an item of a row is a width, whatever direction its own items run in.
#[test]
fn a_flex_basis_of_a_percentage_in_a_row_reads_no_height() {
    let work = |basis: LengthValue| {
        let mut card = column();
        card.flex_basis = basis;
        let cards = node(
            style(Display::Flex),
            vec![node(card, vec![fixed(40., 20.)])],
        );
        let stretched = node(style(Display::Block), vec![cards]);
        let row = node(style(Display::Flex), vec![stretched, fixed(20., 60.)]);
        assert_fresh(page(row, 1, LengthValue::Auto), &[])[0][0]
    };
    assert_eq!(work(LengthValue::Percent(0.25)), work(px(75.)));
}

/// Two items in one row of a grid: one of `share` of the row's height, around a box of a part of
/// that, and one of `tall`.
fn grid_of_shares(share: LengthValue, tall: f32, edit: fn(&mut BoxStyle)) -> Node {
    let mut grid = style(Display::Grid);
    let length = |width| GridTrackSize::Length(px(width));
    grid.grid.columns = vec![length(100.), length(100.)];
    edit(&mut grid);
    let inner = node(sized(px(20.), LengthValue::Percent(0.5)), vec![]);
    let item = node(sized(LengthValue::Auto, share), vec![inner]);
    node(grid, vec![item, fixed(30., tall)])
}

/// A percentage in a grid refers to a row. The grid has fitted its rows to the height they add up
/// to, so the columns around it keep their layouts once that height is given.
#[test]
fn a_percentage_of_a_row_reads_no_height_around_the_grid() {
    let work = |depth, share| {
        let grid = grid_of_shares(share, 60., |_| {});
        assert_fresh(page(grid, depth, px(30.)), &[])[0][0]
    };
    let added = |share| [1, 2, 3].map(|depth| work(depth + 1, share) - work(depth, share));
    assert_eq!(added(LengthValue::Percent(1.)), added(px(60.)));
}

/// The item follows its row where a taller box, a height of the grid's own, a share of that height
/// or a gap in percent changes the row. The heights of the item and of the box in it are those of
/// Chromium and Firefox, for every height of the page.
#[test]
fn a_percentage_of_a_row_follows_the_row() {
    type Edited = fn(&mut BoxStyle);
    let near: [(Edited, [i32; 2]); 8] = [
        (|_| {}, [60, 30]),
        (|s| s.size[1] = px(100.), [100, 50]),
        (|s| s.size[1] = LengthValue::Percent(1.), [60, 30]),
        (|s| s.min_size[1] = px(100.), [100, 50]),
        (|s| s.max_size[1] = px(40.), [60, 30]),
        (|s| s.max_size[1] = LengthValue::Percent(0.5), [60, 30]),
        (
            |s| s.grid.rows = vec![GridTrackSize::Length(LengthValue::Percent(0.5))],
            [30, 15],
        ),
        (
            |s| {
                s.gap[1] = LengthValue::Percent(0.1);
                s.grid.columns = vec![GridTrackSize::Length(px(100.))];
            },
            [0, 0],
        ),
    ];
    for (edit, heights) in near {
        for height in [LengthValue::Auto, px(30.), px(200.)] {
            // The page, two columns and the grid come before the items.
            let edits = [
                Edit::Style(6, sized(px(30.), px(90.))),
                Edit::Style(4, sized(LengthValue::Auto, LengthValue::Percent(0.5))),
                Edit::Style(6, sized(px(30.), px(10.))),
                Edit::Style(0, wide_column(200.)),
            ];
            let grid = grid_of_shares(LengthValue::Percent(1.), 60., edit);
            let page = page(grid, 2, height);
            for how in [Lay::Fresh, Lay::FreshInSteps] {
                let first = turns(&ConstraintSpace::default(), &page, &[], how).0;
                assert_eq!([4, 5].map(|at| first[0][at].2.height), heights.map(units));
            }
            assert_fresh(page, &edits);
        }
    }
}

/// In a block or a column, the percentages refer to the height that the columns around it have
/// from the page. A resize kept the layouts of those columns, which nothing in the grid read. The
/// heights are those of Chromium and Firefox.
#[test]
fn a_percentage_reaches_the_columns_once_its_grid_is_none() {
    let mut taller = wide_column(300.);
    taller.size[1] = px(130.);
    let grids: [(fn(&mut BoxStyle), _, _); 2] = [
        (|_| {}, style(Display::Block), 30),
        (|s| s.grid.columns.truncate(1), column(), 15),
    ];
    for (columns, after, height) in grids {
        for depth in [1, 2] {
            let grid = grid_of_shares(LengthValue::Percent(1.), 60., columns);
            let page = page(grid, depth, px(200.));
            let edits = [
                Edit::Style(0, taller.clone()),
                Edit::Style(depth + 1, after.clone()),
            ];
            let edited = turns(&ConstraintSpace::default(), &page, &edits, Lay::Edited).0;
            assert_eq!(edited[2][depth + 3].2.height, units(height));
            assert_fresh(page, &edits);
        }
    }
}

/// An item whose `flex-basis` is `stretch` is as high as a column of a definite height, and has no
/// height in one that is only measured for its own. A resize keeps the first.
#[test]
fn an_item_stretched_along_a_column_keeps_its_height_after_a_resize() {
    for around in [Display::Grid, Display::Flex] {
        for direction in [FlexDirection::Column, FlexDirection::ColumnReverse] {
            let mut inner = column();
            inner.flex_direction = direction;
            let mut item = style(Display::Block);
            item.flex_basis = LengthValue::Keyword(SizeKeyword::Stretch);
            item.flex_shrink = 0.;
            let inner = node(
                inner,
                vec![node(item, vec![]), text(style(Display::Block), 5)],
            );
            let around = node(style(around), vec![node(column(), vec![inner])]);
            let page = node(
                style(Display::Block),
                vec![node(style(Display::Block), vec![around])],
            );
            let resized = |width| Edit::Style(0, sized(px(width), LengthValue::Auto));
            assert_fresh(page, &[resized(300.), resized(280.)]);
        }
    }
}
