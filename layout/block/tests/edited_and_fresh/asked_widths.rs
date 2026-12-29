//! Boxes asked for their content widths by a box around them, where the answer leaves no record
//! of what is inside.
use super::*;

/// The root asks itself for its widths, and no record holds that question.
#[test]
fn an_edit_shows_in_the_width_that_the_root_asked_itself() {
    let tree = block(vec![block(vec![text(style(Display::Block), 1)])]);
    let edits = [5, 2].map(|words| Edit::Text(2, words));
    assert_fresh_in(ConstraintSpace::default(), tree, &edits);
}

/// After the first edit the wide block finds the widths of the block in it in the cache.
#[test]
fn an_edit_shows_in_widths_that_were_found_again() {
    let mut fitted = style(Display::Block);
    fitted.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
    let words = block(vec![text(style(Display::Block), 1)]);
    let tree = block(vec![node(fitted, vec![hidden(vec![]), words])]);
    let mut other = style(Display::None);
    other.flex_basis = px(30.);
    let edits = [Edit::Style(2, other), Edit::Text(4, 5), Edit::Text(4, 2)];
    assert_fresh(tree, &edits);
}

/// Whether the column may be narrower depends on all that is in it. The first edit in a row
/// takes no frame for each of its buttons.
#[test]
fn the_first_edit_in_a_row_costs_little_for_its_buttons() {
    let words = |n| text(style(Display::Block), n);
    let button = || row(vec![words(1)]);
    let work = |buttons: usize| {
        let mut growing = style(Display::Block);
        (growing.flex_grow, growing.flex_basis) = (1., px(0.));
        let rows = (0..3).map(|_| {
            let buttons = row((0..buttons).map(|_| button()).collect());
            row(vec![node(growing.clone(), vec![words(6), buttons])])
        });
        let inside = 4 + 2 * buttons;
        let edits = [0, 1, 2].map(|row| Edit::Text(3 + row * inside, 9));
        let [work, _] = assert_fresh(block(rows.collect()), &edits);
        work
    };
    for work in [work(4), work(12)] {
        assert!(work[1..].iter().all(|edit| edit * 3 < work[0]), "{work:?}");
    }
}

/// An automatic column reads the width given to its item, not what the item answers for its
/// content. An edit in the item stops there, however many rows the grid has.
#[test]
fn an_edit_stays_in_a_grid_item_of_a_given_width() {
    let words = |n| text(style(Display::Block), n);
    let work = |rows: usize| {
        let mut buttons = grid(Display::Grid, 1);
        buttons.grid.columns = [GridTrackSize::Auto].into();
        let given = node(sized(px(99.), px(20.)), vec![words(1)]);
        let mut inside = vec![given];
        inside.extend((0..rows).map(|_| words(2)));
        let tree = block(vec![node(buttons, inside)]);
        assert_fresh(tree, &[2, 1, 2].map(|n| Edit::Text(3, n)))[0][2..].to_vec()
    };
    assert_eq!(work(2), work(20));
}

/// A row fitted to its content asks itself for its widths, and its record does not hold that. An
/// edit inside that leaves the height shows in its width.
#[test]
fn an_edit_shows_in_the_width_that_a_box_asked_itself() {
    let mut fitted = flex(FlexDirection::Row);
    fitted.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
    let words = block(vec![text(style(Display::Block), 3)]);
    let tree = block(vec![block(vec![node(fitted, vec![words])])]);
    assert_fresh(tree, &[2, 4, 1, 3, 2].map(|n| Edit::Text(4, n)));
}

/// A word wider than the grid makes the column as wide as itself. Its minimum then counts, though
/// the column has room for the whole line.
#[test]
fn an_edit_shows_in_the_column_that_a_long_word_widened() {
    let page = |width| sized(px(width), LengthValue::Auto);
    let mut columns = grid(Display::Grid, 1);
    columns.grid.columns = [GridTrackSize::Auto].into();
    let [unbroken, broken] = wrapping_columns::UNBROKEN;
    let words = |n| block(vec![text(style(Display::Block), n)]);
    let tree = node(
        page(320.),
        vec![node(columns, vec![words(1), words(unbroken)])],
    );
    let edits = [
        Edit::Text(5, broken),
        Edit::Text(5, unbroken),
        Edit::Style(0, page(100.)),
    ];
    let again = [broken, unbroken, broken].map(|n| Edit::Text(5, n));
    assert_fresh(tree, &edits.into_iter().chain(again).collect::<Vec<_>>());
}

/// The nearest box around the words is still in its limits. The row around that shares another
/// row by its content width.
#[test]
fn an_edit_shows_in_the_width_of_a_box_around_one_that_is_in_its_limits() {
    let mut growing = style(Display::Block);
    (growing.flex_grow, growing.flex_basis) = (1., px(0.));
    let mut wide = flex(FlexDirection::Row);
    wide.flex_grow = 1.;
    let words = |n| vec![text(style(Display::Block), n)];
    let left = node(wide.clone(), vec![node(growing.clone(), words(4))]);
    let right = node(wide, vec![node(growing, words(1))]);
    let tree = block(vec![row(vec![left, right])]);
    assert_fresh(tree, &[3, 4, 3, 2, 1].map(|n| Edit::Text(4, n)));
}

/// A box wider than the column around it has the width of its widest word. An edit of a line
/// beside that word leaves the width, and lays out neither the box nor the column again.
#[test]
fn an_edit_stays_in_a_box_as_wide_as_its_longest_word() {
    let mut fitted = flex(FlexDirection::Column);
    fitted.margin = [px(0.), LengthValue::Auto, px(0.), LengthValue::Auto];
    let words = |n| block(vec![text(style(Display::Block), n)]);
    let [few, many] = [2, 40].map(|count| {
        let mut lines = vec![node(sized(px(400.), px(10.)), vec![]), words(4)];
        lines.extend((0..count).map(|_| words(2)));
        let tree = block(vec![node(
            flex(FlexDirection::Column),
            vec![node(fitted.clone(), lines)],
        )]);
        assert_fresh(tree, &[3, 5, 2, 4].map(|n| Edit::Text(5, n)))[0].clone()
    });
    assert_eq!(few[1..], many[1..]);
}

/// A turn rolled back drops what was known of its text, and with it that a box around the text
/// has read its minimum. The last text is as wide on one line and has a lower minimum.
#[test]
fn an_edit_shows_in_a_minimum_that_was_read_before_a_rollback() {
    let [unbroken, broken] = wrapping_columns::UNBROKEN;
    let mut empty = style(Display::Block);
    empty.flex_basis = px(0.);
    let mut held = flex(FlexDirection::Row);
    held.max_size[0] = LengthValue::Percent(1.);
    held.margin[1] = px(-3.);
    let inside = row(vec![text(style(Display::Block), 6), node(empty, vec![])]);
    let page = BoxStyle {
        size: [px(200.), LengthValue::Auto],
        ..flex(FlexDirection::Row)
    };
    let edits = [
        Edit::Text(4, unbroken),
        Edit::Undone(vec![Edit::Text(4, 12)]),
        Edit::Style(0, page),
        Edit::Text(4, broken),
    ];
    let tree = row(vec![row(vec![node(held, vec![inside])])]);
    assert_fresh_in(ConstraintSpace::default(), tree, &edits);
}

/// The box around the text is as wide as the text beside it, so the many blocks beside that box
/// are not read again. The general solver lays out the row, which asks its item for its widths.
#[test]
fn an_edit_in_a_box_that_keeps_its_widths_does_not_read_the_blocks_beside_it() {
    let words = |n| text(style(Display::Block), n);
    let work = |blocks: usize| {
        let mut list = vec![block(vec![words(1), words(6)])];
        list.extend((0..blocks).map(|_| words(9)));
        let mut general = style(Display::Block);
        general.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
        let page = block(vec![row(vec![block(vec![block(list)]), text(general, 1)])]);
        SPENT.take();
        assert_fresh(page, &[2, 3, 1, 2, 3].map(|n| Edit::Text(5, n)));
        // The last two of the runs, in whole turns and in steps.
        let runs: Vec<_> = SPENT
            .take()
            .rchunks(6)
            .map(|run| run[1..].to_vec())
            .collect();
        runs[..2].to_vec()
    };
    assert_eq!(work(4), work(40));
}

/// The column that wraps is asked for its widths at the height it gets, which it cannot tell
/// alone. The box around the text is as wide as before, whatever that answer is.
#[test]
fn an_edit_below_a_column_that_wraps_ends_at_a_box_that_keeps_its_widths() {
    let words = |n| text(style(Display::Block), n);
    let wide = block(vec![words(1), words(6)]);
    let mut wraps = style(Display::Flex);
    wraps.flex_direction = FlexDirection::Column;
    wraps.flex_wrap = FlexWrap::Wrap;
    let mut page = wraps.clone();
    page.flex_wrap = FlexWrap::Nowrap;
    page.align_items = AlignItems::FlexStart;
    page.size[1] = px(400.);
    let inside = block(vec![block(vec![wide])]);
    let tree = node(page, vec![node(wraps, vec![inside])]);
    assert_fresh(tree, &[2, 3, 1].map(|n| Edit::Text(5, n)));
}

/// The row asks the item that may shrink to nothing only how wide it would be, while the records
/// hold the least width of a box around the edited text too. Only that changes.
#[test]
fn an_edit_of_a_least_width_shows_where_a_row_asked_only_for_the_widest() {
    let words = |n| text(style(Display::Block), n);
    let [unbroken, broken] = wrapping_columns::UNBROKEN;
    let mut shrinks = style(Display::Flex);
    shrinks.min_size[0] = px(0.);
    let beside = block(vec![words(6), row(vec![])]);
    let list = block(vec![block(vec![words(unbroken), beside])]);
    let item = node(shrinks, vec![block(vec![hidden(vec![list])])]);
    let tree = row(vec![block(vec![row(vec![hidden(vec![]), item])])]);
    let shown = |at| Edit::Style(at, style(Display::Block));
    let mut narrow = tree.0.clone();
    narrow.size[0] = px(50.);
    let edits = [
        shown(6),
        shown(3),
        Edit::Text(9, broken),
        Edit::Style(0, narrow),
    ];
    assert_fresh(tree, &edits);
}

/// The row gives its item less than the width set for it, and records what the content allows.
/// The set width is over that, and tells nothing of an edit that leaves the content as wide.
#[test]
fn an_edit_ends_below_an_item_that_is_narrower_than_its_set_width() {
    let words = |n| text(style(Display::Block), n);
    let page = |width| {
        let mut page = style(Display::Flex);
        page.size[0] = px(width);
        page
    };
    let mut item = style(Display::Block);
    item.size[0] = px(120.);
    item.flex_basis = px(4.);
    item.flex_grow = 1.;
    let keeps = block(vec![words(1), block(vec![words(6)])]);
    let tree = node(
        page(400.),
        vec![node(item, vec![block(vec![keeps])]), words(5)],
    );
    let edits = [160., 200., 240.].map(|width| Edit::Style(0, page(width)));
    for resize in edits {
        assert_fresh(tree.clone(), &[resize, Edit::Text(4, 2), Edit::Text(4, 3)]);
    }
}

/// The turn that narrows the page asks the box around the text only how wide it would be. The next
/// one needs its least width, 60px, as the column is asked again for the text beside it.
#[test]
fn a_least_width_that_was_not_asked_for_is_not_kept() {
    let words = |display, n| text(style(display), n);
    let mut narrow = style(Display::Flex);
    narrow.max_size[0] = px(30.);
    for around in [Display::Block, Display::Grid] {
        for beside in [Display::None, Display::Block] {
            let mut list = flex(FlexDirection::Column);
            (list.size[0], list.align_items) = (px(150.), AlignItems::FlexStart);
            let mut long = style(around);
            long.grid.columns = vec![GridTrackSize::Auto];
            let long = node(
                long,
                vec![words(Display::Block, wrapping_columns::UNEVEN[1])],
            );
            let page = block(vec![node(list, vec![long, words(beside, 1)])]);
            assert_fresh(page, &[Edit::Style(0, narrow.clone()), Edit::Text(4, 2)]);
        }
    }
}

/// The edit makes the row around its text wider. That row is in a grid's column of a given width,
/// so the grid and what is around it are as wide as before. The climb ends below the grid, however
/// many rows that has. In the other column, every box around the row follows it.
#[test]
fn an_edit_stops_below_a_box_that_does_not_follow_a_wider_one_inside() {
    let words = |n| text(style(Display::Block), n);
    let mut columns = style(Display::Grid);
    columns.grid.columns = vec![GridTrackSize::Length(px(200.)), GridTrackSize::MinContent];
    let mut fitted = flex(FlexDirection::Column);
    fitted.align_items = AlignItems::FlexStart;
    let mut centred = style(Display::Block);
    centred.margin = [px(0.), LengthValue::Auto, px(0.), LengthValue::Auto];
    let page = |rows: usize, column: usize| {
        let mut items: Vec<_> = (0..2 * rows).map(|_| words(2)).collect();
        items[column] = node(fitted.clone(), vec![row(vec![words(1)]), words(2)]);
        let grid = node(columns.clone(), items);
        node(
            flex(FlexDirection::Column),
            vec![node(centred.clone(), vec![grid])],
        )
    };
    let work = |rows| assert_fresh(page(rows, 0), &[2, 3, 1, 4].map(|n| Edit::Text(5, n)));
    let [few, many] = [2, 20].map(|rows| work(rows)[0][1..].to_vec());
    assert_eq!(few, many);

    let [long, short, middle] = wrapping_columns::ONE_WORD;
    let edits = [long, short, middle, 3, long].map(|n| Edit::Text(6, n));
    assert_fresh(page(2, 1), &edits);
}

/// A box with a limit that is a keyword is as wide as its own width says and its content allows.
/// The boxes around it read both again after an edit of the content.
#[test]
fn an_edit_shows_beside_a_width_that_a_keyword_limits() {
    let word = |keyword| LengthValue::Keyword(keyword);
    let limited = |width, min, max| {
        let mut s = flex(FlexDirection::Row);
        (s.size[0], s.min_size[0], s.max_size[0]) = (px(width), min, max);
        s
    };
    let boxes = [
        limited(150., word(SizeKeyword::MaxContent), LengthValue::Auto),
        limited(30., word(SizeKeyword::MinContent), LengthValue::Auto),
        limited(60., LengthValue::Auto, word(SizeKeyword::MaxContent)),
        limited(60., LengthValue::Auto, word(SizeKeyword::MinContent)),
    ];
    let mut fitted = style(Display::Block);
    fitted.size[0] = word(SizeKeyword::FitContent);
    let mut grid = grid(Display::Grid, 1);
    grid.grid.columns = [GridTrackSize::Auto].into();
    grid.grid_container.justify_items = GridAlignment::Standard(AlignSelf::Start);
    for outer in [fitted, grid] {
        for limited in &boxes {
            let words = block(vec![text(style(Display::Block), 2)]);
            let inner = block(vec![node(limited.clone(), vec![words])]);
            let tree = block(vec![node(outer.clone(), vec![inner])]);
            assert_fresh(tree, &[1, 8, 3, 10, 2].map(|n| Edit::Text(5, n)));
        }
    }
}

/// A grid asks its items for the widths of their content alone, without their limits. A
/// `max-content` minimum then does not stand for the narrowest width.
#[test]
fn a_grid_reads_the_narrowest_content_of_an_item_with_a_keyword_limit() {
    let word = |keyword| LengthValue::Keyword(keyword);
    let keywords = [SizeKeyword::MaxContent, SizeKeyword::MinContent];
    for (min, max) in [
        (word(keywords[0]), LengthValue::Auto),
        (word(keywords[1]), LengthValue::Auto),
        (LengthValue::Auto, word(keywords[0])),
        (LengthValue::Auto, word(keywords[1])),
    ] {
        for display in [style(Display::Block), flex(FlexDirection::Row)] {
            let mut grid = grid(Display::Grid, 1);
            grid.grid.columns = [GridTrackSize::Length(px(200.))].into();
            let mut limited = display;
            (limited.min_size[0], limited.max_size[0]) = (min, max);
            let item = node(limited, vec![text(style(Display::Block), -2)]);
            let tree = block(vec![block(vec![node(grid, vec![item])])]);
            assert_kept(&tree, &[-5, -1, -9].map(|n| Edit::Text(4, n)));
        }
    }
}

/// 0 window > 1 box, a text as wide as its one line, which its host was asked for alone. Each edit makes
/// the width of the box depend on another width of the text, or on none, and back.
#[test]
fn an_edit_after_another_width_of_a_box_as_wide_as_its_one_line() {
    use SizeKeyword::{FitContent, MaxContent, MinContent};
    let widest = LengthValue::Keyword(MaxContent);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    for page in [
        style(Display::Block),
        style(Display::Flex),
        column,
        grid(Display::Grid, 1),
    ] {
        let window = |width| BoxStyle {
            size: [px(width), px(200.)],
            position: Position::Relative,
            ..page.clone()
        };
        for position in [Position::Absolute, Position::Static] {
            let mut fitted = sized(widest, LengthValue::Auto);
            (fitted.position, fitted.inset[1]) = (position, px(10.));
            let changes: [fn(&mut BoxStyle); 9] = [
                |s| s.size[0] = LengthValue::Auto,
                |s| s.size[0] = LengthValue::Keyword(MinContent),
                |s| s.size[0] = LengthValue::Keyword(FitContent),
                |s| s.size[0] = px(90.),
                |s| s.max_size[0] = LengthValue::Percent(0.5),
                |s| s.max_size[0] = LengthValue::Keyword(MinContent),
                |s| s.min_size[0] = px(130.),
                |s| s.inset[3] = px(5.),
                |s| s.display = Display::None,
            ];
            let mut edits = vec![];
            for change in changes {
                let mut other = fitted.clone();
                change(&mut other);
                for width in [100., 300.] {
                    edits.extend([Edit::Style(1, other.clone()), Edit::Text(1, -2)]);
                    edits.push(Edit::Style(0, window(width)));
                    edits.extend([-5, -1].map(|n| Edit::Text(1, n)));
                    edits.extend([Edit::Style(1, fitted.clone()), Edit::Text(1, -4)]);
                }
            }
            assert_fresh(node(window(100.), vec![text(fitted, -3)]), &edits);
        }
    }
}

/// 0 grid > 1 to 4 texts, in a column as wide as its texts on one line and another. The first column was
/// asked for those widths alone. Each edit makes it read the longest words, or gives it other texts.
#[test]
fn an_edit_after_another_size_of_a_column_as_wide_as_its_texts() {
    use GridTrackSize::{Auto, Fr, MaxContent, MinContent};
    let both = |min, max| GridTrackSize::MinMax(Box::new((min, max)));
    let page = |first, width| {
        let mut s = grid(Display::Grid, 2);
        (s.grid.columns, s.size[0]) = ([first, Auto].into(), px(width));
        s
    };
    let of = |change: fn(&mut BoxStyle)| {
        let mut s = style(Display::Block);
        change(&mut s);
        s
    };
    let items = [
        of(|s| s.grid_item.placement[0] = [GridLine::Auto, GridLine::Span(2)]),
        of(|s| s.grid_item.placement[0] = [GridLine::Line(2), GridLine::Auto]),
        of(|s| s.size[0] = LengthValue::Keyword(SizeKeyword::MinContent)),
        of(|s| s.min_size[0] = LengthValue::Keyword(SizeKeyword::MinContent)),
        of(|s| s.position = Position::Absolute),
        of(|s| s.display = Display::None),
    ];
    let columns = [
        MinContent,
        Auto,
        both(MinContent, MaxContent),
        both(MaxContent, Fr(1.)),
        both(GridTrackSize::Length(px(20.)), MaxContent),
    ];
    for width in [90., 400.] {
        let words = |n| text(style(Display::Block), n);
        let mut edits = vec![];
        for item in items.clone() {
            edits.extend([Edit::Style(1, item), Edit::Text(1, -5), Edit::Text(3, -1)]);
            edits.extend([Edit::Style(1, style(Display::Block)), Edit::Text(1, -2)]);
        }
        for column in columns.clone() {
            edits.extend([Edit::Style(0, page(column, width)), Edit::Text(1, -4)]);
            edits.push(Edit::Style(0, page(MaxContent, 250.)));
            edits.extend([Edit::Text(3, -6), Edit::Text(3, -2)]);
        }
        let texts = [-3, -1, -2, -4].map(words);
        assert_fresh(node(page(MaxContent, width), texts.into()), &edits);
    }
}
