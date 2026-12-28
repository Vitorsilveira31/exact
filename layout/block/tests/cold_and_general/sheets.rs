//! Items that share cells in a grid with a height: a scrolling body and a panel over all its rows.
use super::*;
use GridTrackSize::{Auto, Fr, Length, MinMax};

const HEAD: usize = 0;
const BODY: usize = 1;
const PANEL: usize = 2;
const MIDDLE: usize = 3;

/// A head over all columns, a body that scrolls and a panel over all rows and columns, and an
/// item in the middle, in the first and in the last column. `edit` changes the grid and them.
fn sheet(rows: [GridTrackSize; 3], edit: impl Fn(&mut BoxStyle, &mut [(BoxStyle, f32)])) -> Node {
    let mut grid = style(Display::Grid);
    grid.size = [px(240.), px(200.)];
    grid.grid.columns = vec![Auto, Fr(1.), Auto];
    grid.grid.rows = rows.into();
    let item = |lines: [[i32; 2]; 2], width, height| {
        let mut s = style(Display::Block);
        s.grid_item.placement = lines.map(|axis| axis.map(GridLine::Line));
        s.size[0] = width;
        (s, height)
    };
    let mut items = [
        item([[1, -1], [1, 2]], LengthValue::Auto, 24.),
        item([[1, -1], [1, -1]], LengthValue::Auto, 300.),
        item([[1, -1], [1, -1]], LengthValue::Auto, 90.),
        item([[2, 3], [2, 3]], LengthValue::Auto, 30.),
        item([[1, 2], [3, 4]], px(20.), 16.),
        item([[3, 4], [3, 4]], px(50.), 40.),
    ];
    items[BODY].0.overflow = [Overflow::Auto; 2];
    edit(&mut grid, &mut items);
    let children = items.map(|(s, height)| {
        let mut content = style(Display::Block);
        content.size[1] = px(height);
        node(s, vec![node(content, vec![])])
    });
    node(grid, children.into())
}

type Edit = fn(&mut BoxStyle, &mut [(BoxStyle, f32)]);

fn check(rows: &[GridTrackSize; 3], edit: Edit, expected: [[f32; 4]; 6]) {
    check_page(sheet(rows.clone(), edit), 1, expected);
}

/// Holds the items of a sheet, which ends the page, to `expected`.
fn check_boxes(root: &Node, expected: [[f32; 4]; 6]) {
    for tree in [solve(root, u32::MAX), solve(root, 1), solve_in_turn(root)] {
        let all = boxes(&tree);
        let items = &all[all.len() - 12..];
        assert_eq!([0, 2, 4, 6, 8, 10].map(|i| items[i]), expected);
    }
}

/// Holds the items of a sheet, which ends the page, to `expected`, and the fast path to its cost,
/// where the page lays the sheet out `times`.
fn check_page(root: Node, times: u32, expected: [[f32; 4]; 6]) {
    check_boxes(&root, expected);
    // Tracks of given sizes, which no item changes.
    let fixed = |sizes: [f32; 3]| sizes.map(|size| Length(px(size)));
    let given = sheet(fixed([24., 136., 40.]), |grid, items| {
        grid.grid.columns = fixed([20., 170., 50.]).into();
        items[BODY].0.overflow = [Overflow::Hidden; 2];
    });
    let [charged, least] = [&root, &given].map(|root| solve_and_charge(root, u32::MAX).1);
    // The general solver would charge about four times as much for the sheet.
    assert!(charged < (1 + times) * least, "{charged} {least}");
}

/// The items' boxes are Chromium's, and Firefox's but where a comment says otherwise.
#[test]
fn items_over_a_flexible_row_add_only_their_own_minimum_to_it() {
    let auto = [Auto, Fr(1.), Auto];
    // The head, the body, the panel, the middle, and the items in the last row.
    let plain = [
        [0., 0., 240., 24.],
        [0., 0., 240., 200.],
        [0., 0., 240., 200.],
        [20., 24., 170., 136.],
        [0., 160., 20., 40.],
        [190., 160., 50., 40.],
    ];
    let with = |changes: &[(usize, [f32; 4])]| {
        let mut expected = plain;
        changes.iter().for_each(|&(i, new)| expected[i] = new);
        expected
    };
    check(&auto, |_, _| {}, plain);
    check(&auto, |_, items| items[PANEL].1 = 260., plain);
    let panel: Edit = |_, items| items[PANEL].0.size[1] = px(180.);
    check(&auto, panel, with(&[(PANEL, [0., 0., 240., 180.])]));
    let head: Edit = |_, items| items[HEAD].0.size[0] = px(230.);
    check(&auto, head, with(&[(HEAD, [0., 0., 230., 24.])]));

    // What scrolls or has a minimum may be taller than its row.
    let scrolls: Edit = |_, items| {
        items[MIDDLE].1 = 180.;
        items[MIDDLE].0.overflow = [Overflow::Auto; 2];
    };
    check(&auto, scrolls, plain);
    let least: Edit = |_, items| {
        items[MIDDLE].1 = 180.;
        items[MIDDLE].0.min_size[1] = px(0.);
        items[MIDDLE].0.margin = [px(4.), px(0.), px(6.), px(0.)];
    };
    let inset = [20., 28., 170., 126.];
    check(&auto, least, with(&[(MIDDLE, inset)]));
    let gaps: Edit = |grid, items| {
        grid.gap = [px(7.), px(9.)];
        items[PANEL].0.min_size[1] = px(180.);
        items[PANEL].0.margin = [px(5.); 4];
    };
    let apart = [
        (PANEL, [5., 5., 230., 190.]),
        (MIDDLE, [27., 33., 156., 118.]),
    ];
    check(&auto, gaps, with(&apart));

    // Its content is the least height of the row for an item in that row alone.
    let tall: Edit = |_, items| items[MIDDLE].1 = 180.;
    let grown = [
        [0., 0., 240., 24.],
        [0., 0., 240., 244.],
        [0., 0., 240., 244.],
        [20., 24., 170., 180.],
        [0., 204., 20., 40.],
        [190., 204., 50., 40.],
    ];
    check(&auto, tall, grown);
    // Firefox shares what a panel of 260px lacks among all the rows.
    let high: Edit = |_, items| items[PANEL].0.min_size[1] = px(260.);
    let shared = [
        [0., 0., 240., 24.],
        [0., 0., 240., 260.],
        [0., 0., 240., 260.],
        [20., 24., 170., 196.],
        [0., 220., 20., 40.],
        [190., 220., 50., 40.],
    ];
    check(&auto, high, shared);
    let least: Edit = |_, items| {
        items[PANEL].0.size[1] = px(100.);
        items[PANEL].0.min_size[1] = px(260.);
    };
    check(&auto, least, shared);
    let zero = [Auto, MinMax(Box::new((Length(px(0.)), Fr(1.)))), Auto];
    let both: Edit = |_, items| {
        items[PANEL].0.min_size[1] = px(260.);
        items[MIDDLE].1 = 180.;
    };
    check(&zero, both, with(&[(PANEL, [0., 0., 240., 260.])]));

    // A factor below 1 leaves space, which the other rows share.
    let half = [
        [0., 0., 240., 58.],
        [0., 0., 240., 200.],
        [0., 0., 240., 200.],
        [20., 58., 170., 68.],
        [0., 126., 20., 74.],
        [190., 126., 50., 74.],
    ];
    check(&[Auto, Fr(0.5), Auto], |_, _| {}, half);
    let wide: Edit = |_, items| items[HEAD].0.min_size[0] = px(400.);
    let widened = [
        [0., 0., 400., 24.],
        [0., 0., 400., 200.],
        [0., 0., 400., 200.],
        [20., 24., 330., 136.],
        [0., 160., 20., 40.],
        [350., 160., 50., 40.],
    ];
    check(&auto, wide, widened);
}

/// Above its greatest height, a grid takes from its flexible row what scrolls in it, whatever the
/// row's minimum. The boxes are Chromium's and Firefox's.
#[test]
fn a_flexible_row_gives_way_to_a_greatest_height() {
    let zero = || MinMax(Box::new((Length(px(0.)), Fr(1.))));
    // The grid, and the grid in a column that has the greatest height in its place.
    let pages = |middle: GridTrackSize, edit: Edit| {
        let grid = |most| {
            sheet([Auto, middle.clone(), Auto], |grid, items| {
                grid.size[1] = LengthValue::Auto;
                (grid.min_size[1], grid.max_size[1]) = (px(0.), most);
                for i in [BODY, PANEL] {
                    items[i].0.grid_item.placement[1] = [2, 3].map(GridLine::Line);
                }
                items[PANEL].1 = 10.;
                edit(grid, items);
            })
        };
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.max_size[1] = px(200.);
        [grid(px(200.)), node(column, vec![grid(LengthValue::Auto)])]
    };
    let check = |edit: Edit, expected: [[f32; 4]; 6]| {
        for middle in [zero(), Fr(1.)] {
            for (root, times) in pages(middle, edit).into_iter().zip(1..) {
                check_page(root, times, expected);
            }
        }
    };
    let plain = [
        [0., 0., 240., 24.],
        [0., 24., 240., 136.],
        [0., 24., 240., 136.],
        [20., 24., 170., 136.],
        [0., 160., 20., 40.],
        [190., 160., 50., 40.],
    ];
    check(|_, _| {}, plain);
    let mut half = plain;
    half[MIDDLE][3] = 68.;
    let percent: Edit = |_, items| items[MIDDLE].0.size[1] = LengthValue::Percent(0.5);
    check(percent, half);
    let gap: Edit = |grid, items| {
        grid.gap[1] = px(7.);
        items[PANEL].0.margin = [px(5.); 4];
    };
    let mut apart = plain;
    apart[BODY] = [0., 31., 240., 122.];
    apart[PANEL] = [5., 36., 230., 112.];
    apart[MIDDLE] = [20., 31., 170., 122.];
    check(gap, apart);
    // An item that does not scroll keeps the height of its content, and so does its row.
    let mut over = plain;
    for item in &mut over[BODY..=MIDDLE] {
        item[3] = 150.;
    }
    (over[4][1], over[5][1]) = (174., 174.);
    for root in pages(Fr(1.), |_, items| items[MIDDLE].1 = 150.) {
        check_boxes(&root, over);
    }
}

/// A height that a column gives the grid, but that is no basis for percentages, is shared like
/// any other. The boxes are Chromium's and Firefox's.
#[test]
fn a_flexible_row_fills_a_height_from_a_column_without_one() {
    let check = |edit: Edit, expected| {
        let grid = |limits| {
            sheet([Auto, Fr(1.), Auto], |grid, items| {
                grid.size[1] = LengthValue::Auto;
                (grid.min_size[1], grid.max_size[1]) = limits;
                (grid.flex_grow, grid.flex_shrink) = (1., 0.);
                for i in [BODY, PANEL] {
                    items[i].0.grid_item.placement[1] = [2, 3].map(GridLine::Line);
                }
                (items[BODY].1, items[PANEL].1) = (50., 10.);
                edit(grid, items);
            })
        };
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.min_size[1] = px(320.);
        let none = (LengthValue::Auto, LengthValue::Auto);
        check_page(node(column, vec![grid(none)]), 2, expected);
        // Limits of its own give the grid the same height.
        check_page(grid((px(320.), px(500.))), 1, expected);
    };
    let plain = [
        [0., 0., 240., 24.],
        [0., 24., 240., 256.],
        [0., 24., 240., 256.],
        [20., 24., 170., 256.],
        [0., 280., 20., 40.],
        [190., 280., 50., 40.],
    ];
    check(|_, _| {}, plain);
    let mut parts = plain;
    (parts[HEAD][3], parts[PANEL][3]) = (12., 128.);
    let percent: Edit = |_, items| {
        items[HEAD].0.size[1] = LengthValue::Percent(0.5);
        items[PANEL].0.size[1] = LengthValue::Percent(0.5);
        items[MIDDLE].0.size[1] = LengthValue::Percent(1.);
    };
    check(percent, parts);
    let gap: Edit = |grid, items| {
        grid.gap[1] = px(7.);
        items[PANEL].0.margin = [px(5.); 4];
    };
    let mut apart = plain;
    apart[BODY] = [0., 31., 240., 242.];
    apart[PANEL] = [5., 36., 230., 232.];
    apart[MIDDLE] = [20., 31., 170., 242.];
    check(gap, apart);
    let mut over = plain;
    (over[BODY], over[PANEL]) = ([0., 0., 240., 320.], [0., 0., 240., 320.]);
    let all_rows: Edit = |_, items| {
        for i in [BODY, PANEL] {
            items[i].0.grid_item.placement[1] = [1, -1].map(GridLine::Line);
        }
    };
    check(all_rows, over);
    // More content than the least height of the column.
    let tall = [
        [0., 0., 240., 24.],
        [0., 24., 240., 350.],
        [0., 24., 240., 350.],
        [20., 24., 170., 350.],
        [0., 374., 20., 40.],
        [190., 374., 50., 40.],
    ];
    check(|_, items| items[BODY].1 = 350., tall);
}

/// The boxes are Chromium's, and Firefox's but where a comment says otherwise.
#[test]
fn a_flexible_row_without_a_height_grows_under_the_content_over_it() {
    let auto = [Auto, Fr(1.), Auto];
    let high = |row: f32| {
        let last = 24. + row;
        [
            [0., 0., 240., 24.],
            [0., 0., 240., last + 40.],
            [0., 0., 240., last + 40.],
            [20., 24., 170., row],
            [0., last, 20., 40.],
            [190., last, 50., 40.],
        ]
    };
    check(
        &auto,
        |grid, _| grid.size[1] = LengthValue::Auto,
        high(236.),
    );
    // The head's row takes the height of its content from the panel's, whatever its minimum is.
    let empty: Edit = |grid, items| {
        grid.size[1] = LengthValue::Auto;
        items[HEAD].0.min_size[1] = px(0.);
    };
    check(&auto, empty, high(236.));
    // Under the content of the item in the row alone.
    let low: Edit = |grid, items| {
        grid.size[1] = LengthValue::Auto;
        items[BODY].1 = 50.;
        items[PANEL].1 = 10.;
    };
    check(&auto, low, high(30.));
    let gaps: Edit = |grid, items| {
        grid.size[1] = LengthValue::Auto;
        grid.gap = [px(9.), px(7.)];
        items[PANEL].0.margin = [px(5.); 4];
    };
    let mut apart = high(236.);
    apart[PANEL] = [5., 5., 230., 290.];
    apart[MIDDLE] = [29., 31., 152., 222.];
    check(&auto, gaps, apart);
    let margins: Edit = |grid, items| {
        grid.size[1] = LengthValue::Auto;
        items[BODY].0.size[1] = px(100.);
        items[PANEL].0.margin = [px(5.), px(0.), px(9.), px(0.)];
        items[PANEL].1 = 150.;
    };
    let mut inset = high(100.);
    inset[BODY][3] = 100.;
    inset[PANEL] = [0., 5., 240., 150.];
    check(&auto, margins, inset);
    // Over the last two rows.
    let below: Edit = |grid, items| {
        grid.size[1] = LengthValue::Auto;
        items[BODY].0.size[1] = px(60.);
        items[PANEL].0.grid_item.placement[1] = [2, 4].map(GridLine::Line);
    };
    let mut lower = high(50.);
    lower[BODY][3] = 60.;
    lower[PANEL] = [0., 24., 240., 90.];
    check(&auto, below, lower);
    // A height of the panel itself counts while the head's row is at its minimum, 0 and then 6px.
    // Firefox gives the middle row 136px both times.
    fn panel(grid: &mut BoxStyle, items: &mut [(BoxStyle, f32)]) {
        grid.size[1] = LengthValue::Auto;
        items[HEAD].0.min_size[1] = px(0.);
        items[BODY].1 = 100.;
        items[PANEL].0.size[1] = px(200.);
    }
    let mut own = high(160.);
    own[PANEL][3] = 200.;
    check(&auto, panel, own);
    let low: Edit = |grid, items| {
        panel(grid, items);
        items[HEAD].0.min_size[1] = px(6.);
    };
    let mut own = high(154.);
    own[PANEL][3] = 200.;
    check(&auto, low, own);
    let least: Edit = |grid, _| {
        grid.size[1] = LengthValue::Auto;
        grid.min_size[1] = px(320.);
    };
    check(&auto, least, high(256.));
    let zero = [Auto, MinMax(Box::new((Length(px(0.)), Fr(1.)))), Auto];
    for rows in [zero, [Auto, Fr(2.), Auto]] {
        check(
            &rows,
            |grid, _| grid.size[1] = LengthValue::Auto,
            high(236.),
        );
    }
}
