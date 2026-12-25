//! The rows and columns of a grid share its free space again when the content of one changes.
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
