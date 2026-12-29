//! The rows and columns of a grid share its free space again when the content of one changes.
use super::wrapping_columns::NARROW;
use super::*;

/// Two columns, whose rows share what a height of 60 leaves.
fn root(s: BoxStyle, heights: &[f32]) -> Node {
    let item = |&height| {
        let content = node(sized(LengthValue::Auto, px(height)), vec![]);
        node(style(Display::Block), vec![content])
    };
    node(s, heights.iter().map(item).collect())
}

/// The new content is as tall as its row was, which had grown to that by its share.
#[test]
fn content_as_tall_as_its_stretched_row_takes_from_the_other_rows() {
    let base = grid(Display::Grid, 2);
    let tall = BoxStyle {
        size: [LengthValue::Auto, px(60.)],
        ..base.clone()
    };
    let least = BoxStyle {
        min_size: [LengthValue::Auto, px(60.)],
        ..base
    };
    let mut dense = tall.clone();
    dense.grid_container.auto_flow.packing = GridPacking::Dense;
    // The rows are 26 and 34, then 32 and 28.
    for s in [tall.clone(), least, dense] {
        let root = root(s, &[10., 14., 22., 0.]);
        assert_fresh(root, &[Edit::Style(4, sized(LengthValue::Auto, px(26.)))]);
    }
    // The row in the middle is as tall as its content, and takes no share. The others are 21 and
    // 29, then 24.5 and 25.5.
    let mut fixed = tall;
    fixed.grid.rows = vec![
        GridTrackSize::Auto,
        GridTrackSize::Length(px(10.)),
        GridTrackSize::Auto,
    ];
    let root = root(fixed, &[10., 14., 10., 10., 22., 0.]);
    assert_fresh(root, &[Edit::Style(4, sized(LengthValue::Auto, px(21.)))]);
}

/// The new content is as wide as its column was, which had grown to that by its share. The columns
/// are 120 and 200, then 160 each, as in Chromium and Firefox.
#[test]
fn content_as_wide_as_its_stretched_column_takes_from_the_other_columns() {
    let mut s = style(Display::Grid);
    s.grid.columns = vec![GridTrackSize::Auto; 2];
    s.grid.rows = vec![GridTrackSize::Length(px(16.)); 2];
    let items = [1, 2, 1, 3].map(|words| text(style(Display::Block), words));
    assert_fresh(node(s, items.into()), &[Edit::Text(3, 3)]);
}

/// The second column is 120 wide while an item in it spans an implicit one as well, then 240, as in
/// Chromium and Firefox.
#[test]
fn an_item_that_leaves_an_implicit_column_takes_the_column_away() {
    let mut s = style(Display::Grid);
    s.grid.columns = vec![GridTrackSize::Length(px(80.)), GridTrackSize::Auto];
    let mut placed = style(Display::Block);
    placed.grid_item.placement[0] = [GridLine::Line(2), GridLine::Span(2)];
    let mut root = root(s, &[10.; 7]);
    root.2.push(node(style(Display::Block), vec![]));
    root.2.push(node(placed, vec![]));
    assert_fresh(root, &[Edit::Style(16, style(Display::Block))]);
}

/// The first item leaves the second row, which is then 10 high instead of 30, as in Chromium and
/// Firefox.
#[test]
fn an_item_that_spans_one_row_less_takes_its_height_from_the_next_row() {
    let height = |h| sized(LengthValue::Auto, px(h));
    let item = |s| node(s, vec![node(height(10.), vec![])]);
    for flow in [GridPacking::Dense, GridPacking::Sparse] {
        let mut s = grid(Display::Grid, 2);
        s.grid_container.auto_flow.packing = flow;
        let mut tall = height(60.);
        tall.grid_item.placement[1][0] = GridLine::Span(2);
        let mut second = style(Display::Block);
        second.grid_item.placement[0][0] = GridLine::Line(2);
        let auto = || style(Display::Block);
        let items = [tall, auto(), second, auto(), auto()].map(item);
        assert_fresh(node(s, items.into()), &[Edit::Style(1, height(10.))]);
    }
}

/// The baseline of a row is that of the item aligned to its baseline, or else of its first or
/// last item.
#[test]
fn an_item_that_leaves_the_baseline_no_longer_gives_the_grid_its_own() {
    let plain = style(Display::Block);
    let styles = [AlignSelf::Baseline, AlignSelf::LastBaseline].map(|align| {
        let (mut own, mut in_grid) = (plain.clone(), plain.clone());
        own.align_self = align;
        in_grid.grid_item.align_self = GridAlignment::Standard(align);
        [own, in_grid]
    });
    for aligned in styles.into_iter().flatten() {
        let item = |i| match i {
            5 => text(plain.clone(), 1),
            _ => node(plain.clone(), vec![]),
        };
        let edits = [&aligned, &plain, &aligned, &plain].map(|s| Edit::Style(5, s.clone()));
        // The place of the text beside the grid shows the baseline.
        for align in [AlignItems::Baseline, AlignItems::LastBaseline] {
            let mut row = style(Display::Flex);
            row.align_items = align;
            let mut s = grid(Display::Grid, 3);
            s.size[0] = px(240.);
            let grid = node(s, (0..6).map(item).collect());
            let root = node(row, vec![grid, text(plain.clone(), 1)]);
            assert_fresh(root, &edits);
        }
    }
}

/// Its rows give a box with a ratio a width, and so the columns, once its height is definite.
#[test]
fn a_grid_that_stretches_a_ratio_has_no_natural_height() {
    let mut ratio = style(Display::Block);
    ratio.aspect_ratio = Some(AspectRatio::new(3., 1.));
    for (item, natural) in [(style(Display::Block), true), (ratio, false)] {
        let mut tree = SimpleTree::default();
        let s = grid(Display::Grid, 2);
        let grid = tree.insert(None, s.clone());
        tree.insert(Some(grid), item);
        let arena = FragmentArena::default();
        assert_eq!(natural_height_item(&tree, &arena, grid, &s), natural);
    }
}

/// The widest text of the first column gets shorter. A box as wide as the longest word of its text
/// does not hold the column at 120, though that text is 120 wide in one line. The columns are 80
/// each, as in Chromium.
#[test]
fn a_box_as_wide_as_its_longest_word_does_not_hold_its_column() {
    let mut s = BoxStyle {
        size: [px(160.), LengthValue::Auto],
        ..style(Display::Grid)
    };
    s.grid.columns = vec![GridTrackSize::Auto; 2];
    s.grid.rows = vec![GridTrackSize::Length(px(48.)); 3];
    let word = sized(
        LengthValue::Keyword(SizeKeyword::MinContent),
        LengthValue::Auto,
    );
    let limited = BoxStyle {
        max_size: [
            LengthValue::Keyword(SizeKeyword::MinContent),
            LengthValue::Auto,
        ],
        ..style(Display::Block)
    };
    let line = |words| text(style(Display::Block), words);
    let around = |s| node(s, vec![line(3)]);
    for word in [around(word.clone()), around(limited), text(word, 3)] {
        let long = around(style(Display::Block));
        let items = vec![long, line(1), line(1), line(1), word, line(1)];
        assert_fresh(node(s.clone(), items), &[Edit::Text(2, 1)]);
    }
}

/// In a grid of 300 the box of 124 widens the second column to 84, which is what the least width
/// of the text, 40, leaves of it. The text gets its one line of 200. The boxes are Chromium's and
/// Firefox's.
#[test]
fn a_box_over_an_automatic_and_a_flexible_column_counts_the_least_width_of_a_text() {
    let grid = |width| BoxStyle {
        grid: GridStyle {
            columns: vec![
                GridTrackSize::Auto,
                GridTrackSize::Fr(2.),
                GridTrackSize::Fr(1.),
            ],
            ..Default::default()
        },
        display: Display::Grid,
        ..sized(px(width), LengthValue::Auto)
    };
    let mut below = style(Display::Block);
    below.grid_item.placement[1][0] = GridLine::Line(2);
    let mut over = sized(px(124.), px(10.));
    over.grid_item.placement = [[1, 3], [1, 2]].map(|lines| lines.map(GridLine::Line));
    over.grid_item.justify_self = GridAlignment::Standard(AlignSelf::Center);
    // An app's text can give its one line without its least width, also in a first layout.
    for words in [5, -5] {
        let items = vec![text(below.clone(), words), node(over.clone(), vec![])];
        let tree = node(grid(300.), items);
        let edits = [400., 300., 250., 300.].map(|width| Edit::Style(0, grid(width)));
        assert_fresh(tree.clone(), &edits);
        let boxes = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
        for boxes in [0, 2, 4].map(|n| &boxes[n]) {
            let at = [boxes[1].2.width, boxes[2].1.x];
            assert_eq!(at, [units(200), units(80)]);
        }
    }
}

/// The box of 172 leaves the automatic column 148 of 320, then 128 of 300, less than the one line
/// of its text. The boxes are Chromium's and Firefox's.
#[test]
fn a_box_over_a_fixed_and_a_flexible_column_narrows_an_automatic_one() {
    let mut root = style(Display::Grid);
    root.grid.columns = vec![
        GridTrackSize::Auto,
        GridTrackSize::Length(px(6.)),
        GridTrackSize::Fr(2.),
    ];
    let mut over = sized(px(172.), px(10.));
    over.grid_item.placement[0] = [GridLine::Line(2), GridLine::Span(2)];
    for words in [5, -5] {
        let items = vec![
            text(style(Display::Block), words),
            node(over.clone(), vec![]),
        ];
        let tree = node(root.clone(), items);
        let edits = [300., 320.].map(|width| {
            let size = [px(width), LengthValue::Auto];
            Edit::Style(
                0,
                BoxStyle {
                    size,
                    ..root.clone()
                },
            )
        });
        assert_fresh(tree.clone(), &edits);
        let space = ConstraintSpace {
            available: [Available::Definite(units(320)), Available::MaxContent],
            ..Default::default()
        };
        let boxes = turns(&space, &tree, &edits, Lay::Edited).0;
        for (n, width) in [148, 128, 148].into_iter().enumerate() {
            let at = [boxes[n][1].2.width, boxes[n][2].1.x];
            assert_eq!(at, [units(width); 2]);
        }
    }
}

/// The first column takes all that the box of 100 lacks, as the factor of the other flexible one
/// is 0. The boxes are Chromium's and Firefox's.
#[test]
fn a_box_over_a_flexible_column_and_one_of_factor_0_widens_the_first() {
    let mut root = sized(px(80.), LengthValue::Auto);
    root.display = Display::Grid;
    let [two, none, one] = [2., 0., 1.].map(GridTrackSize::Fr);
    root.grid.columns = vec![two, none, GridTrackSize::Length(px(20.)), one];
    let mut over = sized(LengthValue::Auto, px(10.));
    over.min_size[0] = px(100.);
    over.grid_item.placement[0] = [1, 4].map(GridLine::Line);
    over.grid_item.justify_self = GridAlignment::Standard(AlignSelf::End);
    let tree = node(root, vec![node(over, vec![])]);
    let boxes = turns(&ConstraintSpace::default(), &tree, &[], Lay::Edited).0;
    assert_eq!([boxes[0][1].1.x, boxes[0][1].2.width], [0, 100].map(units));
}

/// A column of 80 reaches into the padding of a grid of 60, as the box in its first item cannot be
/// narrower. Once it can, the column is 60 wide, as in Chromium. The second item needs no more,
/// though its text is 120 wide in one line.
#[test]
fn a_column_as_wide_as_a_box_that_shrank_fits_the_grid_again() {
    let mut s = BoxStyle {
        size: [px(60.), LengthValue::Auto],
        padding: [px(20.); 4],
        ..style(Display::Grid)
    };
    s.grid.columns = vec![GridTrackSize::Auto];
    s.grid.rows = vec![GridTrackSize::Length(px(48.)); 4];
    let least = BoxStyle {
        min_size: [px(80.), LengthValue::Auto],
        ..style(Display::Block)
    };
    let given = |width| sized(px(width), LengthValue::Auto);
    // One line of the first box is still 80 wide after the first edit, and 40 after the second.
    for (before, after) in [(least, style(Display::Block)), (given(80.), given(40.))] {
        let first = node(style(Display::Block), vec![text(before, 2)]);
        let mut items = vec![first];
        items.extend([3, 1, 1].map(|words| text(style(Display::Block), words)));
        let (tree, edits) = (node(s.clone(), items), [Edit::Style(2, after)]);
        assert_fresh(tree.clone(), &edits);
        let boxes = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
        assert_eq!([0, 1].map(|n| boxes[n][3].2.width), [units(80), units(60)]);
    }
}

/// The column is wide enough for the text of 120px, but the text's padding or margin of 13px is
/// not in the width that sizes it. The text wraps, until it is one word that sticks out.
#[test]
fn a_text_beside_its_percentage_edge_shows_its_least_width() {
    let [unbroken, broken] = wrapping_columns::UNBROKEN;
    let mut s = style(Display::Grid);
    s.size[0] = px(130.);
    s.grid.columns = vec![GridTrackSize::Auto];
    let tenth = LengthValue::Percent(0.1);
    for (padding, margin) in [(tenth, px(0.)), (px(0.), tenth)] {
        let mut item = style(Display::Block);
        item.size[1] = px(60.);
        item.padding[1] = padding;
        item.margin[1] = margin;
        item.grid_item.justify_self = GridAlignment::Standard(AlignSelf::End);
        let edits = [6, broken, unbroken].map(|words| Edit::Text(1, words));
        assert_fresh(node(s.clone(), vec![text(item, broken)]), &edits);
    }
}

/// `align-content` puts space before the first row and between the rows, so an edited row
/// alone in its row starts where the browsers have it, not at the edge or a gap from the next.
#[test]
fn an_edited_row_stays_where_align_content_puts_it() {
    for align in [
        AlignContent::End,
        AlignContent::Center,
        AlignContent::SpaceBetween,
        AlignContent::SpaceEvenly,
    ] {
        for size in [[px(200.), LengthValue::Auto], [LengthValue::Auto, px(200.)]] {
            let mut rows = grid(Display::Grid, 1);
            rows.align_content = align;
            [rows.size[1], rows.min_size[1]] = size;
            rows.grid.rows = vec![GridTrackSize::Length(px(20.)); 5];
            let item = || node(style(Display::Block), vec![text(style(Display::Block), 1)]);
            let tree = node(rows, (0..5).map(|_| item()).collect());
            for row in 0..5 {
                assert_fresh(block(vec![tree.clone()]), &[Edit::Text(3 + 2 * row, 30)]);
            }
        }
    }
}

/// The general solver gives the widths of a box whose lines are packed in reverse. An edit in
/// it moves the columns, though no other size shows it: the rows have given heights.
#[test]
fn the_widths_of_a_box_the_fast_path_declines_size_its_column_after_an_edit() {
    let reverse = |words| {
        let s = BoxStyle {
            flex_wrap: FlexWrap::WrapReverse,
            ..flex(FlexDirection::Row)
        };
        node(s, vec![text(style(Display::Block), words)])
    };
    for columns in [
        [GridTrackSize::Auto, GridTrackSize::Fr(1.)],
        [GridTrackSize::Fr(1.), GridTrackSize::Fr(1.)],
        [GridTrackSize::MaxContent, GridTrackSize::Auto],
    ] {
        let mut s = sized(px(200.), px(60.));
        s.display = Display::Grid;
        s.grid.columns = columns.to_vec();
        s.grid.rows = vec![GridTrackSize::Length(px(30.)); 2];
        let around = block(vec![reverse(1)]);
        let line = text(style(Display::Block), 1);
        let tree = node(s, vec![around, line, reverse(2)]);
        let edits = [(3, 3), (3, 1), (6, 4), (6, 1), (3, 2)];
        assert_fresh(tree, &edits.map(|(at, words)| Edit::Text(at, words)));
    }
}

/// An edit of a text places the items again, and so does the width of a grid as wide as its
/// content. An item that names its row can leave cells before it free, which takes a search.
#[test]
fn an_edit_in_a_grid_finds_the_free_cells_again() {
    let named = |row| {
        let mut s = style(Display::Block);
        s.grid_item.placement[1][0] = GridLine::Line(row);
        s
    };
    let item = |s, words| node(s, vec![text(style(Display::Block), words)]);
    let mut as_content = grid(Display::Grid, 2);
    as_content.grid.columns = vec![GridTrackSize::Auto; 2];
    for (columns, outside) in [
        (grid(Display::Grid, 1), Display::Block),
        (grid(Display::Grid, 2), Display::Block),
        (as_content, Display::Flex),
    ] {
        for row in 1..4 {
            // A grid of fewer than four items is laid out again as a whole.
            let items = vec![
                item(style(Display::Block), 1),
                item(named(row), 2),
                item(style(Display::Block), 3),
                item(style(Display::Block), 2),
                item(style(Display::Block), 4),
            ];
            let root = node(style(outside), vec![node(columns.clone(), items)]);
            let edits = [(3, 40), (5, 4), (7, 40), (3, 1), (7, 1)];
            assert_fresh(root, &edits.map(|(at, words)| Edit::Text(at, words)));
        }
    }
}

/// Under `dense` packing, an edit that opens a hole moves the items that fill it, and one that
/// closes it puts them back.
#[test]
fn an_edit_opens_and_closes_a_hole_in_a_dense_grid() {
    let item = |edit: fn(&mut BoxStyle)| {
        let mut s = style(Display::Block);
        edit(&mut s);
        s
    };
    let mut dense = grid(Display::Grid, 3);
    dense.grid_container.auto_flow.packing = GridPacking::Dense;
    let holes = [
        item(|s| s.grid_item.placement[0][0] = GridLine::Span(2)),
        item(|s| s.grid_item.placement[0][0] = GridLine::Line(1)),
        item(|s| s.grid_item.placement[1][0] = GridLine::Line(1)),
        item(|s| s.position = Position::Absolute),
        item(|s| s.display = Display::None),
        item(|s| s.order = 1),
    ];
    for hole in holes {
        // The third of seven, the last of its row, and the fifth.
        for at in [5, 9] {
            let edits = [hole.clone(), item(|_| {})].map(|s| Edit::Style(at, s));
            assert_fresh(
                root(dense.clone(), &[10., 14., 22., 6., 9., 30., 12.]),
                &edits,
            );
        }
    }
}

/// An item that names its row moves to another one, into a cell that is taken, and back into
/// the flow of the others. Its text grows while earlier items are below it. A row aligns the
/// grid by its baseline.
#[test]
fn an_edit_moves_or_grows_an_item_in_a_named_row() {
    let at = |row: GridLine, column: GridLine| {
        let mut s = style(Display::Block);
        s.grid_item.placement = [[column, GridLine::Auto], [row, GridLine::Auto]];
        s
    };
    let line = GridLine::Line;
    let mut row = style(Display::Flex);
    row.align_items = AlignItems::Baseline;
    let mut tall = sized(px(20.), px(50.));
    tall.flex_shrink = 0.;
    let root = |cells: [(i32, i32); 5]| {
        let mut s = grid(Display::Grid, 2);
        s.size[0] = px(200.);
        // Stretched to its row, the text in the first column shows the height of the row.
        let item = |(row, column)| text(at(line(row), line(column)), 4 * column - 3);
        let items = cells.map(item).into();
        let items = vec![node(tall.clone(), vec![]), node(s, items)];
        node(row.clone(), items)
    };
    for index in 3..8 {
        for cells in [
            [(3, 1), (1, 1), (2, 2), (1, 2), (2, 1)],
            [(2, 1), (1, 1), (1, 2), (2, 2), (3, 1)],
            [(1, 1), (2, 1), (1, 2), (2, 2), (3, 1)],
        ] {
            assert_fresh(
                root(cells),
                &[9, 3, 1].map(|words| Edit::Text(index, words)),
            );
        }
        let edits = [
            at(line(3), line(2)),
            at(line(5), line(1)),
            at(line(1), line(1)),
            at(line(-1), line(1)),
            at(GridLine::Auto, GridLine::Auto),
            at(line(2), line(2)),
        ];
        let in_order = root([(1, 1), (1, 2), (2, 1), (2, 2), (3, 1)]);
        assert_fresh(in_order, &edits.map(|s| Edit::Style(index, s)));
    }
}

/// A row is as high as the vertical text in it, not as that is wide.
#[test]
fn an_edit_keeps_the_height_of_a_row_with_vertical_text() {
    let mut vertical = style(Display::Block);
    vertical.writing.mode = WritingMode::VerticalRl;
    let mut grid = style(Display::Grid);
    grid.grid.columns = vec![GridTrackSize::Length(px(40.))];
    for turned in 0..4 {
        let item = |n| {
            let mut s = style(Display::Block);
            if n == turned {
                s = vertical.clone();
            }
            text(s, [3, 1, 2, 1][n])
        };
        let root = block(vec![node(grid.clone(), (0..4).map(item).collect())]);
        for edited in 2..6 {
            assert_fresh(
                root.clone(),
                &[Edit::Text(edited, 4), Edit::Text(edited, 1)],
            );
        }
    }
}

/// Vertical text turns horizontal, and is then as high as its column is wide. It stays in the middle
/// of a row that the text beside it holds open.
#[test]
fn text_that_turns_horizontal_stays_in_the_middle_of_its_row() {
    let mut horizontal = style(Display::Block);
    horizontal.align_self = AlignSelf::Center;
    let mut vertical = horizontal.clone();
    vertical.writing.mode = WritingMode::VerticalRl;
    horizontal.leaf_sizing = LeafSizing::BlockText;
    let mut grid = style(Display::Grid);
    grid.grid.columns = vec![GridTrackSize::Length(px(48.)); 2];
    grid.grid_container.auto_flow.packing = GridPacking::Dense;
    let mut items: Vec<_> = [2, 4, 3, 4, 2]
        .map(|n| text(style(Display::Block), n))
        .into();
    items[2] = text(vertical, 3);
    let root = block(vec![node(grid, items)]);
    assert_fresh(root, &[Edit::Style(4, horizontal)]);
}

/// A column with a grid of twelve texts.
fn tiles(columns: Vec<GridTrackSize>, tile: impl Fn(usize) -> BoxStyle) -> Node {
    in_grid(columns, (0..12).map(|i| text(tile(i), 3)).collect())
}

fn in_grid(columns: Vec<GridTrackSize>, items: Vec<Node>) -> Node {
    let mut grid = style(Display::Grid);
    grid.grid.columns = columns;
    grid.size[0] = LengthValue::Percent(1.);
    block(vec![node(column(), vec![node(grid, items)])])
}

fn tile(ratio: AspectRatio) -> BoxStyle {
    BoxStyle {
        size: [LengthValue::Percent(1.), LengthValue::Auto],
        aspect_ratio: Some(ratio),
        ..style(Display::Block)
    }
}

fn flexible() -> GridTrackSize {
    let zero = GridTrackSize::Length(px(0.));
    GridTrackSize::MinMax(Box::new((zero, GridTrackSize::Fr(1.))))
}

/// The column gives the grid the height of its content, which widens no tile. So the grid is laid
/// out once, and an edit costs about as much as among texts without a ratio.
#[test]
fn a_grid_of_ratios_with_a_width_keeps_its_layout_at_its_content_height() {
    let edits = [(4, 2), (5, 20), (6, 3), (7, 1)].map(|(i, words)| Edit::Text(i, words));
    let work = |ratio: bool| {
        let grid = tiles(vec![flexible(); 4], |i| {
            let mut tile = tile(AspectRatio::new(1., 1.));
            tile.aspect_ratio = tile.aspect_ratio.filter(|_| ratio);
            tile.align_self = AlignSelf::Start;
            tile.order = -(i as i32);
            tile
        });
        assert_fresh(grid, &edits)
    };
    for (ratios, plain) in work(true).iter().zip(work(false)) {
        for (ratio, plain) in ratios.iter().zip(plain) {
            assert!(*ratio <= plain + plain / 4 + 1, "{ratio} {plain}");
        }
    }
}

/// A board of squares in a block that auto margins make as wide as its content.
fn fitting_board(tile: impl Fn(i32) -> BoxStyle, texts: &[i32]) -> Node {
    let mut fitting = style(Display::Block);
    (fitting.margin[1], fitting.margin[3]) = (LengthValue::Auto, LengthValue::Auto);
    let texts = (0..).zip(texts).map(|(i, &n)| text(tile(i), n)).collect();
    let board = node(grid(Display::Grid, 4), texts);
    node(column(), vec![node(fitting, vec![board])])
}

/// The board asks each text for its size without a wrap, and none for its longest word. In columns
/// as wide as the widest text no other text wraps. `justify-self` moves no square, since each is as
/// wide as its column.
#[test]
fn a_board_of_squares_asks_no_text_for_its_longest_word() {
    let tile = |i| {
        let mut square = tile(AspectRatio::new(1., 1.));
        square.order = i % 3 - 1;
        if i % 2 == 1 {
            square.grid_item.justify_self = GridAlignment::Standard(AlignSelf::End);
        }
        square
    };
    let page = fitting_board(tile, &[-1, -2, -3, -4, -1, -2, -3]);
    let space = in_width(1000);
    let before = MEASURED.get();
    turns(&space, &page, &[], Lay::Fresh);
    assert_eq!(MEASURED.get() - before, 0);
    let edits = [(5, -6), (5, -2), (6, -3), (9, 5), (9, -1)].map(|(i, n)| Edit::Text(i, n));
    assert_fresh_in(space, page, &edits);
}

/// A `1fr` column is at least as wide as the longest word in its squares, so four of them overflow a
/// narrower page. Those that start at 0 share its width. Both as in Chromium and Firefox.
#[test]
fn a_long_word_in_a_square_widens_only_columns_that_start_at_their_content() {
    let word = wrapping_columns::ONE_WORD[0];
    for (column, width) in [(GridTrackSize::Fr(1.), 640), (flexible(), 400)] {
        let mut page = fitting_board(|_| tile(AspectRatio::new(1., 1.)), &[word; 4]);
        page.2[0].2[0].0.grid.columns.fill(column);
        let boxes = turns(&in_width(400), &page, &[], Lay::Fresh).0.remove(0);
        assert_eq!(boxes[2].2.width, units(width));
        assert_fresh_in(
            in_width(400),
            page,
            &[Edit::Text(3, 1), Edit::Text(3, word)],
        );
    }
}

/// A text in an absolute square widens no column, in Chromium too.
#[test]
fn an_absolute_square_widens_no_column() {
    let tile = |i| BoxStyle {
        position: [Position::Static, Position::Absolute][i as usize],
        ..tile(AspectRatio::new(1., 1.))
    };
    let mut page = fitting_board(tile, &[-1, -3]);
    page.2[0].2[0].0.position = Position::Relative;
    let boxes = turns(&in_width(1000), &page, &[], Lay::Fresh).0.remove(0);
    assert_eq!(boxes[2].2.width, units(4 * 40));
    assert_fresh_in(
        in_width(1000),
        page,
        &[Edit::Text(4, -5), Edit::Text(3, -2)],
    );
}

/// A square is at least as high as its text, and its column as wide as that, 16px in Chromium. Not
/// where it clips the text, or where its row does not stretch it. A maximum height of the grid
/// changes no width.
#[test]
fn a_text_higher_than_wide_widens_the_columns_of_squares() {
    use AlignSelf::{Auto, Center, End, Start, Stretch};
    let forms = |clips: bool| [Auto, Stretch, Center, Start, End].map(|align| (clips, align));
    for (clips, align_self) in forms(false).into_iter().chain(forms(true)) {
        let mut square = tile(AspectRatio::new(1., 1.));
        square.align_self = align_self;
        if clips {
            square.overflow = [Overflow::Hidden; 2];
        }
        let is_wider = !clips && matches!(align_self, Auto | Stretch);
        for most in [None, Some(5.), Some(12.), Some(29.)] {
            for count in [1, 5] {
                let mut page = fitting_board(|_| square.clone(), &[NARROW; 5][..count]);
                page.2[0].2[0].0.max_size[1] = most.map_or(LengthValue::Auto, px);
                let boxes = turns(&in_width(320), &page, &[], Lay::Fresh).0.remove(0);
                let width = units(if is_wider { 64 } else { 40 });
                assert_eq!(boxes[2].2.width, width, "{align_self:?} {clips} {most:?}");
                assert_fresh(page, &[Edit::Text(3, 1), Edit::Text(3, NARROW)]);
            }
        }
    }
}

/// A box with a ratio inside depends on a height, as a wrapping column does. However many there
/// are, none is taken for such a column, so four times the cards cost four times the work.
#[test]
fn a_grid_of_many_cards_with_ratios_keeps_its_layout_at_its_content_height() {
    let edits = [(4, 2), (6, 20), (8, 3), (10, 1)].map(|(i, words)| Edit::Text(i, words));
    let work = |count: usize| {
        let picture = text(tile(AspectRatio::new(1., 1.)), 3);
        let card = node(style(Display::Block), vec![picture]);
        assert_fresh(in_grid(vec![flexible(); 4], vec![card; count]), &edits)
    };
    for (many, few) in work(96).iter().zip(work(24)) {
        for (many, few) in many.iter().zip(few) {
            assert!(*many <= 4 * few, "{many} {few}");
        }
    }
}

/// Columns that take their width from the tiles, and tiles in columns the grid adds.
#[test]
fn ratios_size_the_columns_of_a_grid_with_a_width_at_any_height() {
    let edits = [(4, 2), (5, 20), (6, 3), (7, 1), (5, 1)].map(|(i, words)| Edit::Text(i, words));
    let auto = GridTrackSize::Auto;
    for align in [AlignSelf::Normal, AlignSelf::Stretch] {
        for (columns, last) in [
            (vec![auto.clone(); 3], GridLine::Auto),
            (vec![flexible(), auto.clone()], GridLine::Auto),
            (vec![GridTrackSize::Fr(1.); 3], GridLine::Auto),
            (vec![flexible(); 2], GridLine::Line(5)),
        ] {
            for width in [LengthValue::Percent(0.5), LengthValue::Auto] {
                let grid = tiles(columns.clone(), |i| {
                    let mut tile = tile(AspectRatio::new(1., if i == 5 { 4. } else { 1. }));
                    (tile.size[0], tile.align_self) = (width, align);
                    if i == 11 {
                        tile.grid_item.placement[0][0] = last;
                    }
                    tile
                });
                assert_fresh(grid, &edits);
            }
        }
    }
}

/// The column keeps the grid as it is, and the row around may not take that for its own answer:
/// it asks the column for its width at a height.
#[test]
fn a_grid_that_keeps_its_layout_does_not_answer_for_a_row_around_it() {
    let mut tree = SimpleTree::default();
    let mut s = grid(Display::Grid, 2);
    s.size[0] = LengthValue::Percent(1.);
    let row = tree.insert(None, flex(FlexDirection::Row));
    let column = tree.insert(Some(row), column());
    let grid = tree.insert(Some(column), s);
    tree.insert(Some(grid), tile(AspectRatio::new(3., 1.)));
    let arena = FragmentArena::default();
    let natural = |node| natural_height_item(&tree, &arena, node, tree.style(node));
    assert_eq!([grid, column, row].map(natural), [true, false, false]);
}

/// A row stretches a grid and takes its width from its content at that height, where a tile has
/// the width that its ratio gives it.
#[test]
fn a_row_asks_a_grid_of_ratios_for_its_width_at_its_height() {
    for (tall, grow) in [(12., 0.), (87., 0.), (12., 1.), (87., 1.)] {
        for (width, track) in [
            (LengthValue::Auto, flexible()),
            // The other box leaves it less, so that its content width is its minimum.
            (LengthValue::Percent(1.), GridTrackSize::Auto),
        ] {
            let mut s = style(Display::Grid);
            s.grid.columns = vec![track; 2];
            (s.flex_grow, s.size[0]) = (grow, width);
            let mut tile = tile(AspectRatio::new(3., 1.));
            tile.size[0] = LengthValue::Auto;
            let grid = node(s, vec![node(tile.clone(), vec![]), text(tile, 1)]);
            let side = |height: f32| sized(px(200.), px(height));
            // Directly in the row, or in a column that the row stretches.
            let between = node(column(), vec![grid.clone()]);
            let rows = [grid, between].map(|item| {
                let children = vec![node(side(tall), vec![]), item];
                node(flex(FlexDirection::Row), children)
            });
            let edits = [
                Edit::Style(2, side(50.)),
                Edit::Style(2, side(5.)),
                Edit::Style(2, side(tall)),
            ];
            for row in rows {
                for root in [node(column(), vec![row.clone()]), block(vec![row])] {
                    assert_fresh(root, &edits);
                }
            }
        }
    }
}

/// A box whose height gives it a width widens the grid item around it, and the column, once the
/// row is sized. The item has a ratio itself, so that its own summary says nothing new when the
/// box gets a ratio or comes in.
#[test]
fn a_ratio_inside_an_item_with_a_ratio_widens_its_column() {
    let mut stretching = style(Display::Grid);
    stretching.align_items = AlignItems::Stretch;
    let item = |display| {
        let mut item = style(display);
        item.size[0] = LengthValue::Percent(1.);
        item.aspect_ratio = Some(AspectRatio::new(0.5, 1.));
        item
    };
    let with_ratio = |plain: &BoxStyle| BoxStyle {
        aspect_ratio: Some(AspectRatio::new(3., 1.)),
        ..plain.clone()
    };
    let grid = |item, plain: &BoxStyle| {
        let inside = vec![node(plain.clone(), vec![])];
        block(vec![node(stretching.clone(), vec![node(item, inside)])])
    };
    let mut half = sized(LengthValue::Percent(0.5), LengthValue::Auto);
    half.min_size[1] = LengthValue::Percent(1.);
    let edit = Edit::Style(3, with_ratio(&half));
    assert_fresh(grid(item(Display::Block), &half), &[edit]);
    let least = least(px(0.), LengthValue::Auto);
    let edit = Edit::Style(3, with_ratio(&least));
    assert_fresh(grid(item(Display::Flex), &least), &[edit]);
    let edit = Edit::Add(2, with_ratio(&least));
    assert_fresh(grid(item(Display::Flex), &least), &[edit]);
}

/// The first pass gives an image of 300 by 150 px a column of its natural width. At half its
/// row's height the image is narrower, so the texts beside it wrap less, and the rows share the
/// height that is left. An edit of one item shares it again, and so does another height of the
/// grid. The heights of the grid, the edited text and the image are Chromium's.
#[test]
fn rows_keep_their_share_of_a_height_that_an_image_left() {
    let mut picture = sized(LengthValue::Auto, LengthValue::Percent(0.5));
    picture.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let words = |n| text(style(Display::Block), n);
    let around = |height| {
        let mut s = grid(Display::Grid, 1);
        s.grid.columns.push(GridTrackSize::Auto);
        s.size = [px(320.), height];
        s
    };
    let shrinks_less = BoxStyle {
        flex_shrink: 0.,
        leaf_sizing: LeafSizing::BlockText,
        ..style(Display::Block)
    };
    let edits = [
        Edit::Style(2, shrinks_less),
        Edit::Text(1, 9),
        Edit::Text(1, 5),
        Edit::Style(0, around(px(300.))),
        Edit::Text(1, 9),
        Edit::Style(0, around(LengthValue::Auto)),
    ];
    let image = Node(picture, images::loaded(30, 15), vec![]);
    let root = node(
        around(LengthValue::Auto),
        vec![words(5), words(5), words(2), image],
    );
    assert_fresh(root.clone(), &edits);
    let space = ConstraintSpace::root(
        [Available::Definite(units(320)), Available::MaxContent],
        EnvRevision(0),
    );
    let heights: Vec<_> = (turns(&space, &root, &edits, Lay::Edited).0.iter())
        .map(|boxes| [0, 1, 4].map(|k| boxes[k].2.height.raw() as f32 / 64.))
        .collect();
    let [five, nine] = [[230., 56., 87.], [294., 96., 99.]];
    let given = [[300., 91., 104.5], [300., 99., 100.5]];
    let expected = [five, five, nine, five, given[0], given[1], nine];
    assert_eq!(heights, expected);
}

/// The rows are 32 together, each as tall as its content. A quarter of that is then the row with
/// the percentage, and the other row gets the rest, as in Chromium.
#[test]
fn a_row_shares_the_height_with_a_percentage_row_after_an_edit() {
    let quarter = GridTrackSize::Length(LengthValue::Percent(0.25));
    let mut s = style(Display::Grid);
    s.grid.columns = vec![GridTrackSize::Length(px(80.)); 2];
    let mut explicit = s.clone();
    explicit.grid.rows = vec![quarter.clone(), GridTrackSize::Auto];
    s.grid_container.auto_tracks[1] = vec![quarter, GridTrackSize::Auto];
    for s in [explicit, s] {
        let items = [1; 4].map(|words| text(style(Display::Block), words));
        // The new width leaves the height, and the text of three words needs a second line.
        let narrow = text(sized(px(40.), LengthValue::Auto), 1).0;
        let edits = [Edit::Style(3, narrow), Edit::Text(4, 3), Edit::Text(4, 1)];
        assert_fresh(node(s, items.into()), &edits);
    }
}

/// The first row takes a part of the height that all rows need together, and the other rows share
/// the space that is left. The heights are those of Chromium.
#[test]
fn rows_share_what_a_small_flex_factor_leaves_after_an_edit() {
    let half = GridTrackSize::Fr(0.5);
    let least = GridTrackSize::Length(px(0.));
    let limited = GridTrackSize::MinMax(Box::new((least, half.clone())));
    for (rows, heights) in [
        (vec![half, GridTrackSize::Fr(0.7)], [86, 102, 86]),
        (vec![limited], [64, 80, 64]),
    ] {
        let mut s = style(Display::Grid);
        s.grid.columns = vec![GridTrackSize::Length(px(80.))];
        s.grid.rows = rows;
        let items = [4, 1, 1, 1].map(|words| text(style(Display::Block), words));
        let tree = node(s, items.into());
        let edits = [Edit::Text(4, 3), Edit::Text(4, 1)];
        assert_fresh(tree.clone(), &edits);
        let boxes = turns(&ConstraintSpace::default(), &tree, &edits, Lay::Edited).0;
        let grids = boxes.iter().map(|b| b[0].2.height.raw() / 64);
        assert!(grids.eq(heights));
    }
}

/// An item wider than its lane widens it only where the lane's minimum is automatic.
#[test]
fn a_lane_gets_or_loses_its_automatic_minimum() {
    let lanes = |automatic: [bool; 2]| {
        let mut lanes = grid(Display::GridLanes, 2);
        lanes.size[0] = px(25.);
        lanes.gap = [px(5.); 2];
        for (column, automatic) in lanes.grid.columns.iter_mut().zip(automatic) {
            if automatic {
                *column = GridTrackSize::Fr(1.);
            }
        }
        lanes
    };
    let ratio = BoxStyle {
        aspect_ratio: Some(AspectRatio::new(2., 1.)),
        ..style(Display::Block)
    };
    let all = [[false; 2], [true, false], [false, true], [true; 2]];
    for second in [ratio, sized(LengthValue::Auto, px(5.))] {
        for (first, then) in all.iter().flat_map(|a| all.iter().map(move |b| (*a, *b))) {
            let items = vec![
                node(sized(px(15.), LengthValue::Auto), vec![]),
                node(second.clone(), vec![]),
            ];
            let page = node(style(Display::Block), vec![node(lanes(first), items)]);
            assert_fresh(page, &[then, first].map(|to| Edit::Style(1, lanes(to))));
        }
    }
}

/// Rows as high as their content follow an edit in each of them, and take or lose a height to share.
#[test]
fn rows_as_high_as_their_content_follow_edits() {
    use GridTrackSize::{Fr, MaxContent, MinContent};
    for rows in [
        [MinContent, Fr(1.), MinContent],
        [MaxContent, MinContent, Fr(3.)],
    ] {
        for columns in [1, 2] {
            let mut s = style(Display::Grid);
            s.grid.columns = vec![GridTrackSize::Length(px(80.)); columns];
            s.grid.rows = rows.to_vec();
            let mut tall = s.clone();
            tall.min_size[1] = px(300.);
            let mut two = s.clone();
            two.grid.rows[0] = Fr(1.);
            // 0 grid > 1 to 6 texts
            let items = (0..3 * columns).map(|_| text(style(Display::Block), 3));
            let last = 3 * columns;
            let edits = [
                Edit::Text(1, 9),
                Edit::Text(1, 1),
                Edit::Text(1 + columns, 7),
                Edit::Text(1 + columns, 1),
                Edit::Text(last, 8),
                Edit::Text(last, 3),
                Edit::Style(0, tall),
                Edit::Text(1 + columns, 5),
                Edit::Style(0, s.clone()),
                Edit::Text(1, 6),
                Edit::Style(0, two),
                Edit::Text(1, 2),
                Edit::Style(0, s.clone()),
                Edit::Text(last, 9),
            ];
            assert_fresh(node(s, items.collect()), &edits);
        }
    }
}

/// A grid at the start of a column is as wide as a square in its minimum height makes it, so its
/// width follows a change of that height, of the room and of what is beside it.
#[test]
fn a_grid_follows_its_minimum_height_with_its_width() {
    let mut page = column();
    page.align_items = AlignItems::FlexStart;
    let low = |height| {
        let mut s = style(Display::Grid);
        s.min_size[1] = height;
        s
    };
    let mut square = style(Display::Block);
    square.aspect_ratio = Some(AspectRatio::new(1., 1.));
    let around = |width| {
        let mut s = page.clone();
        s.size[0] = px(width);
        s
    };
    let root = node(
        page.clone(),
        vec![
            node(low(px(250.)), vec![node(square, vec![])]),
            text(style(Display::Block), 5),
        ],
    );
    let edits = [
        Edit::Style(1, low(px(100.))),
        Edit::Style(0, around(80.)),
        Edit::Text(3, 9),
        Edit::Style(1, low(LengthValue::Auto)),
        Edit::Style(1, low(px(60.))),
        Edit::Style(0, around(300.)),
    ];
    assert_fresh(root, &edits);
}

/// An item without a place follows the edits of the items that name their row, and a flexible row
/// those of a minimum height and of what is in the rows.
#[test]
fn free_cells_and_a_filled_minimum_height_follow_edits() {
    use GridTrackSize::{Auto, Fr};
    let named = |row| {
        let mut s = style(Display::Block);
        s.grid_item.placement[1][0] = GridLine::Line(row);
        s
    };
    let filled = |least, columns| {
        let mut s = style(Display::Grid);
        s.grid.columns = vec![Fr(1.); columns];
        s.grid.rows = vec![Auto, Fr(1.), Auto];
        s.min_size[1] = px(least);
        s
    };
    let holder = |s| node(s, vec![text(style(Display::Block), 3)]);
    // 0 grid > 1 in row 3 > 2, 3 without a place > 4, 5 in row 1 > 6, 7 without a place > 8
    let items = [
        named(3),
        style(Display::Block),
        named(1),
        style(Display::Block),
    ];
    let page = node(filled(150., 2), items.map(holder).into());
    let edits = [
        Edit::Text(4, 60),
        Edit::Text(2, 40),
        Edit::Text(6, 200),
        Edit::Text(6, 3),
        Edit::Style(1, named(2)),
        Edit::Text(4, 5),
        Edit::Style(0, filled(20., 2)),
        Edit::Text(2, 9),
        Edit::Style(0, filled(400., 1)),
        Edit::Text(8, 70),
        Edit::Style(3, named(1)),
        Edit::Style(5, style(Display::Block)),
        Edit::Style(0, filled(0., 2)),
        Edit::Text(4, 80),
        Edit::Style(0, filled(300., 2)),
        Edit::Text(2, 2),
    ];
    assert_fresh(page, &edits);
}

/// Items over all rows and columns of a grid with a height, around a flexible one of each, follow
/// edits in the other items and of what they add themselves.
#[test]
fn a_flexible_row_under_items_that_span_it_follows_edits() {
    use GridTrackSize::{Auto, Fr};
    let at = |lines: [[i32; 2]; 2]| {
        let mut s = style(Display::Block);
        s.grid_item.placement = lines.map(|axis| axis.map(GridLine::Line));
        s
    };
    let over = || at([[1, -1], [1, -1]]);
    let mut grid = style(Display::Grid);
    grid.size = [px(240.), px(200.)];
    grid.grid.columns = vec![Auto, Fr(1.), Auto];
    grid.grid.rows = vec![Auto, Fr(1.), Auto];
    let scrolls = BoxStyle {
        overflow: [Overflow::Auto; 2],
        ..over()
    };
    let holder = |s| node(s, vec![text(style(Display::Block), 3)]);
    // 0 grid > 1 head > 2, 3 body > 4, 5 panel > 6, 7 middle > 8, 9 end > 10
    let page = node(
        grid.clone(),
        vec![
            holder(at([[1, -1], [1, 2]])),
            holder(scrolls),
            holder(over()),
            holder(at([[2, 3], [2, 3]])),
            holder(at([[3, 4], [3, 4]])),
        ],
    );
    let sized = |s: &BoxStyle, height| BoxStyle {
        size: [s.size[0], height],
        ..s.clone()
    };
    let mut high = over();
    high.min_size[1] = px(260.);
    let mut low = at([[2, 3], [2, 3]]);
    low.overflow = [Overflow::Hidden; 2];
    let no_height = Edit::Style(0, sized(&grid, LengthValue::Auto));
    let edits = [
        Edit::Text(2, 90),
        Edit::Text(4, 400),
        Edit::Text(6, 300),
        Edit::Text(8, 400),
        Edit::Style(7, low),
        Edit::Text(8, 500),
        Edit::Text(10, 40),
        Edit::Style(0, sized(&grid, px(120.))),
        Edit::Style(5, high),
        Edit::Text(2, 2),
        Edit::Style(7, at([[2, 3], [2, 3]])),
        Edit::Text(8, 2),
        Edit::Style(0, sized(&grid, LengthValue::Auto)),
        Edit::Text(6, 100),
        Edit::Style(5, over()),
        Edit::Style(0, grid),
        Edit::Text(10, 3),
    ];
    assert_fresh(page.clone(), &edits);
    let edits: Vec<_> = std::iter::once(no_height).chain(edits).collect();
    assert_fresh(page, &edits);
}

/// The one flexible row of a grid that a column makes higher follows edits, also where the content
/// outgrows the least height of the column, or a greatest height cuts it.
#[test]
fn a_row_that_fills_a_height_from_a_column_follows_edits() {
    use GridTrackSize::{Auto, Fr};
    let column = |least: f32, most: LengthValue| {
        let mut s = style(Display::Flex);
        s.flex_direction = FlexDirection::Column;
        (s.min_size[1], s.max_size[1]) = (px(least), most);
        s
    };
    let mut grid = style(Display::Grid);
    grid.grid.rows = vec![Auto, Fr(1.), Auto];
    (grid.flex_grow, grid.flex_shrink) = (1., 1.);
    grid.min_size[1] = px(0.);
    let half = BoxStyle {
        size: [LengthValue::Auto, LengthValue::Percent(0.5)],
        ..style(Display::Block)
    };
    let holder = |s| node(s, vec![text(style(Display::Block), 3)]);
    // 0 column > 1 text, 2 grid > 3 head > 4, 5 middle > 6, 7 end > 8
    let page = node(
        column(300., LengthValue::Auto),
        vec![
            text(style(Display::Block), 5),
            node(
                grid,
                vec![
                    holder(style(Display::Block)),
                    holder(style(Display::Block)),
                    holder(style(Display::Block)),
                ],
            ),
        ],
    );
    let edits = [
        Edit::Text(6, 60),
        Edit::Text(1, 200),
        Edit::Text(6, 900),
        Edit::Text(4, 90),
        Edit::Style(0, column(300., px(320.))),
        Edit::Text(8, 80),
        Edit::Text(6, 4),
        Edit::Style(5, half),
        Edit::Text(1, 2),
        Edit::Style(0, column(420., LengthValue::Auto)),
        Edit::Text(4, 2),
        Edit::Style(5, style(Display::Block)),
        Edit::Style(0, column(0., LengthValue::Auto)),
        Edit::Text(8, 3),
    ];
    assert_fresh(page, &edits);
}

/// The rows are higher than the grid may be. They shrink once the box in the second row is as wide
/// as that row is high, although its width stays 0. An edit of a box deeper in the row does the same.
#[test]
fn rows_above_a_maximum_height_follow_what_reads_them() {
    let square = |width| BoxStyle {
        aspect_ratio: Some(AspectRatio::new(1., 1.)),
        ..sized(width, LengthValue::Auto)
    };
    let mut s = style(Display::Grid);
    s.max_size[1] = px(100.);
    s.grid.rows = vec![GridTrackSize::MinMax(Box::new((
        GridTrackSize::Length(px(20.)),
        GridTrackSize::Length(px(60.)),
    )))];
    let line = |height| node(sized(LengthValue::Auto, px(height)), vec![]);
    for deep in [false, true] {
        let mut row = node(square(px(0.)), vec![]);
        if deep {
            row = node(style(Display::Flex), vec![row]);
        }
        let row = node(style(Display::Flex), vec![row]);
        let grid = node(s.clone(), vec![line(10.), row, line(70.)]);
        let root = node(style(Display::Block), vec![grid]);
        let k = 4 + usize::from(deep);
        assert_fresh(
            root,
            &[
                Edit::Style(k, square(LengthValue::Auto)),
                Edit::Style(k, square(px(0.))),
            ],
        );
    }
}

/// 0 page > 1 grid > { 2, 3, 4 texts, more texts }. Text 4 is as high as its row after each edit.
/// With a percentage `min-height` it lets the row begin lower, so that three rows share the free
/// space in two rounds, and the first two get other parts of an odd number of units.
#[test]
fn rows_share_the_free_space_anew_when_an_item_loses_its_minimum_height() {
    let length = |v| GridTrackSize::Length(px(v));
    let grows = GridTrackSize::MinMax(Box::new((length(0.), length(200.))));
    for (height, more) in [(100., 2), (102., 1), (103., 2)] {
        let mut grid = sized(LengthValue::Auto, px(height));
        grid.display = Display::Grid;
        grid.grid.columns = vec![length(40.)];
        grid.grid.rows = vec![grows.clone(), grows.clone()];
        let texts = vec![text(style(Display::Block), 1); 3 + more];
        let page = node(style(Display::Block), vec![node(grid, texts)]);
        let mut bare = style(Display::Block);
        bare.leaf_sizing = LeafSizing::BlockText;
        let mut full = bare.clone();
        full.min_size[1] = LengthValue::Percent(1.);
        let edits = [&full, &bare, &full, &bare].map(|s| Edit::Style(4, s.clone()));
        assert_fresh(page, &edits);
    }
}
