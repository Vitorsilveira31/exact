//! An app edits one text again and again: a clock, a counter, a field. Each edit costs what the
//! box that holds the text costs, however many boxes are beside it.
use super::*;

/// Twelve edits of the text at `at`, each with as many lines as before. None from the second on
/// asks more than `most` boxes a question and reads the widths of as many.
#[track_caller]
fn assert_each_asks(most: u32, tree: Node, at: usize) {
    let edits: Vec<_> = (0..12).map(|n| Edit::Text(at, 1 + n % 2)).collect();
    assert_fresh(tree, &edits);
    #[cfg(debug_assertions)]
    {
        let (asked, read) = (QUESTIONS.take(), WIDTH_ITEMS.take());
        let work: Vec<_> = (asked.iter().zip(&read).skip(2))
            .map(|(asked, [read, _])| asked + read)
            .collect();
        assert!(work.iter().all(|&work| work <= most), "{work:?}");
    }
}

/// The grid is as wide as its columns, which nothing in them changes. Both it and the box around
/// it are as wide as they need to be, so the page reads their widths.
#[test]
fn an_edit_repeated_in_a_grid_of_fixed_columns_stays_in_its_item() {
    let column = || flex(FlexDirection::Column);
    let filled = BoxStyle {
        size: [LengthValue::Auto, LengthValue::Percent(1.)],
        ..column()
    };
    let part = |grow| BoxStyle {
        flex_grow: grow,
        padding: [px(5.); 4],
        ..column()
    };
    let words = || text(style(Display::Block), 2);
    let card = || {
        let parts = [0., 1.].map(|grow| node(part(grow), vec![words()]));
        node(filled.clone(), vec![node(filled.clone(), parts.into())])
    };
    let centered = |mut style: BoxStyle| {
        style.margin = [px(0.), LengthValue::Auto, px(0.), LengthValue::Auto];
        style
    };
    let mut cards = centered(grid(Display::Grid, 2));
    cards.grid.columns = vec![GridTrackSize::Length(px(100.)); 2];
    let mut around = centered(column());
    around.max_size[0] = px(250.);
    for rows in [1, 8] {
        let items = (0..2 * rows).map(|_| card()).collect();
        let inner = node(around.clone(), vec![node(cards.clone(), items)]);
        assert_each_asks(0, node(column(), vec![inner]), 8);
    }
}

/// An item in the fourth column adds two that are as wide as what they hold. The third card
/// stands in one of them. Its own item names a column too, so the general solver lays it out.
#[test]
fn a_text_widens_a_grid_whose_named_columns_are_fixed() {
    let mut cards = grid(Display::Grid, 2);
    cards.grid.columns = vec![GridTrackSize::Length(px(50.)); 2];
    let mut around = flex(FlexDirection::Column);
    for style in [&mut cards, &mut around] {
        style.margin = [px(0.), LengthValue::Auto, px(0.), LengthValue::Auto];
    }
    let mut placed = style(Display::Block);
    placed.grid_item.placement[0][0] = GridLine::Line(4);
    let card = || {
        let words = vec![text(style(Display::Block), 1)];
        let mut named = flex(FlexDirection::Column);
        named.grid_item.placement[0][0] = GridLine::Line(1);
        node(style(Display::Grid), vec![node(named, words)])
    };
    let items = vec![text(placed, 1), card(), card(), card()];
    let inner = node(around, vec![node(cards, items)]);
    let page = node(flex(FlexDirection::Column), vec![inner]);
    assert_fresh(page, &[2, 5, 1, 3, 4].map(|words| Edit::Text(12, words)));
}

/// A row of short texts over a grid of buttons, as in a calendar.
#[test]
fn an_edit_repeated_in_a_cell_of_a_shared_column_stays_in_the_cell() {
    let day = || text(padded(4.), 1);
    let mut button = padded(2.);
    button.min_size[1] = px(36.);
    let button = || node(button.clone(), vec![day()]);
    for weeks in [1, 6] {
        let cells = (0..3).map(|_| day());
        let cells = cells.chain((0..3 * weeks).map(|_| button())).collect();
        let month = node(grid(Display::Grid, 3), cells);
        let page = node(flex(FlexDirection::Column), vec![day(), month]);
        assert_each_asks(0, page, 4);
    }
}

/// A text among many blocks, in an item that takes its whole row.
#[test]
fn an_edit_repeated_among_many_blocks_costs_the_same_each_time() {
    for blocks in [4, 32] {
        let words = || text(style(Display::Block), 2);
        let mut fills = padded(5.);
        fills.flex_grow = 1.;
        fills.flex_basis = px(0.);
        fills.size[0] = LengthValue::Percent(1.);
        fills.max_size[0] = LengthValue::Percent(1.);
        let list = block((0..blocks).map(|_| block(vec![words()])).collect());
        let row = BoxStyle {
            flex_wrap: FlexWrap::Wrap,
            ..flex(FlexDirection::Row)
        };
        let page = block(vec![node(row, vec![node(fills, vec![block(vec![list])])])]);
        assert_each_asks(1, page, 6);
    }
}

/// The label and the row of a form: the label grows over a wrapping row that it has for itself.
#[test]
fn an_edit_repeated_in_a_label_with_a_row_of_its_own_stays_in_the_label() {
    let row = |items| {
        let mut row = flex(FlexDirection::Row);
        row.flex_wrap = FlexWrap::Wrap;
        row.align_items = AlignItems::FlexStart;
        node(row, items)
    };
    let mut label = style(Display::Block);
    label.flex_grow = 1.;
    label.flex_shrink = 0.;
    label.flex_basis = px(0.);
    let page = block(vec![row(vec![text(label.clone(), 1)]), block(vec![])]);
    assert_each_asks(0, page, 2);
    // Beside another item, a shorter word goes up to its line.
    let fixed = node(sized(px(200.), px(10.)), vec![]);
    let words = wrapping_columns::ONE_WORD;
    let page = block(vec![row(vec![fixed, text(label, words[0])])]);
    assert_fresh(page, &[1, 2, 0, 1].map(|n| Edit::Text(3, words[n])));
}

/// The row stretches each column, whose growing item holds the text. The last item leaves the
/// grid to the general solver, which measures the columns before it lays them out. A column's
/// record then holds what both runs asked, so also the first edit ends at the item.
#[test]
fn the_first_edit_in_a_column_that_was_measured_first_stays_in_its_item() {
    let filled = BoxStyle {
        size: [LengthValue::Auto, LengthValue::Percent(1.)],
        ..flex(FlexDirection::Column)
    };
    let grows = BoxStyle {
        flex_grow: 1.,
        padding: [px(5.); 4],
        ..flex(FlexDirection::Column)
    };
    let card = |lines| {
        let words = || text(style(Display::Block), 2);
        let above = (0..lines).map(|_| words()).collect();
        let items = vec![block(above), node(grows.clone(), vec![words()]), words()];
        node(filled.clone(), vec![node(filled.clone(), items)])
    };
    let mut cards = grid(Display::Grid, 2);
    cards.grid.columns = vec![GridTrackSize::Length(px(150.)); 2];
    let mut last = style(Display::Block);
    last.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
    let mut items: Vec<_> = (0..4).flat_map(|_| [card(1), card(4)]).collect();
    items.push(text(last, 1));
    let page = block(vec![block(vec![node(cards, items)])]);
    // Of the first card: the grid, both columns, the first item and its text come before it.
    assert_fresh(page, &[1, 2].map(|words| Edit::Text(8, words)));
    #[cfg(debug_assertions)]
    assert_eq!(QUESTIONS.take()[1..], [0, 0]);
}

/// The line stretches the narrow item. The turn before the last lays it out at the line's height
/// alone and finds its content height in the cache, which its record then does not hold. The text
/// that is hidden last made that content height.
#[test]
fn an_edit_shows_in_a_content_height_that_an_earlier_layout_measured() {
    let words = |n| text(style(Display::Block), n);
    let growing = BoxStyle {
        flex_grow: 1.,
        ..style(Display::Block)
    };
    let mut wide = growing.clone();
    wide.flex_basis = LengthValue::Percent(0.);
    let mut flat = style(Display::Block);
    (flat.flex_basis, flat.min_size[1]) = (px(0.), px(0.));
    let mut filling = flex(FlexDirection::Row);
    (filling.flex_shrink, filling.size[1]) = (0., LengthValue::Percent(1.));
    filling.padding[2] = px(4.);
    let mut half = style(Display::Block);
    half.size[0] = LengthValue::Percent(0.5);
    half.leaf_sizing = LeafSizing::BlockText;
    let hidden = BoxStyle {
        display: Display::None,
        ..half.clone()
    };
    let mut column = flex(FlexDirection::Column);
    column.flex_shrink = 0.;
    let row = node(filling, vec![text(half, 1), block(vec![])]);
    let column = node(column, vec![node(flat, vec![words(2)]), row]);
    let narrow = BoxStyle {
        size: [px(30.), LengthValue::Auto],
        ..flex(FlexDirection::Row)
    };
    let page = |width| BoxStyle {
        size: [px(width), LengthValue::Auto],
        ..flex(FlexDirection::Row)
    };
    let items = vec![
        text(wide, 7),
        node(growing, vec![]),
        node(narrow, vec![column]),
    ];
    let edits = [
        Edit::Style(0, page(500.)),
        Edit::Style(2, style(Display::None)),
        Edit::Style(8, hidden),
    ];
    assert_fresh(node(page(300.), items), &edits);
}

/// The column of the text grows in one that the general solver asks twice: at its content height,
/// and then at the height of its row. Its content fills it at both, so its first layout stays.
#[test]
fn the_first_edit_stays_in_an_item_that_grew_by_nothing() {
    let column = || flex(FlexDirection::Column);
    let grows = BoxStyle {
        flex_grow: 1.,
        ..column()
    };
    let words = || text(style(Display::Block), 2);
    let list = block(vec![block(vec![words(), words()])]);
    let inner = node(grows, vec![list, words()]);
    let fills = |s| BoxStyle {
        flex_basis: LengthValue::Percent(1.),
        size: [LengthValue::Percent(1.), LengthValue::Auto],
        ..s
    };
    let narrow = BoxStyle {
        size: [px(100.), LengthValue::Auto],
        ..column()
    };
    let card = node(narrow, vec![inner, words()]);
    let mut last = style(Display::Block);
    last.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
    let row = node(
        fills(flex(FlexDirection::Row)),
        vec![words(), card, text(last, 1)],
    );
    let around = node(fills(column()), vec![row, words()]);
    let page = node(flex(FlexDirection::Row), vec![around, words()]);
    // The page, its first item, the row, a text, the card, its first item and two blocks.
    assert_fresh(page, &[1, 2].map(|words| Edit::Text(8, words)));
    #[cfg(debug_assertions)]
    assert_eq!(QUESTIONS.take()[1..], [0, 0]);
}

/// The columns are wider than their content, which the fast path does not record. After a resize,
/// an edit in one has the general solver lay out the row to record it, for the edits after it.
/// Where edits and resizes take turns none comes, and the edit costs less.
#[test]
fn an_edit_between_two_resizes_writes_no_records_for_a_later_one() {
    let words = |n| text(style(Display::Block), n);
    let mut wide = column();
    (wide.flex_grow, wide.min_size[0], wide.size[1]) = (1., px(250.), px(400.));
    let list = node(wide, vec![block(vec![words(5), words(1)]); 12]);
    let row = node(flex(FlexDirection::Row), vec![list.clone(), list]);
    let tree = node(wide_column(600.), vec![row]);
    // The last of the turns: `r` resizes the page, `e` edits a text.
    let last = |turns: &str| {
        let edits = turns.chars().enumerate().map(|(n, turn)| match turn {
            'r' => Edit::Style(0, wide_column(610. + 10. * n as f32)),
            _ => Edit::Text(4 + 3 * n, 40),
        });
        let [work, _] = assert_fresh(tree.clone(), &edits.collect::<Vec<_>>());
        *work.last().unwrap()
    };
    let recorded = last("ree");
    assert!(6 * last("rere") < 5 * recorded);
    assert_eq!(last("reree"), recorded);
}

/// Where a wrapping row breaks, an item counts with the least width of its content, which is over
/// its flex basis here. Each edit that keeps that width stays in the text, however many are beside
/// it, also where the fast path leaves another box of the page to the general solver.
#[test]
fn an_edit_stays_in_an_item_that_is_wider_than_its_flex_basis() {
    let row = |flex_wrap| BoxStyle {
        flex_wrap,
        ..flex(FlexDirection::Row)
    };
    let item = BoxStyle {
        flex_grow: 1.,
        flex_basis: px(0.),
        ..column()
    };
    let words = || text(style(Display::Block), 2);
    for wrap in [FlexWrap::Wrap, FlexWrap::WrapReverse] {
        let [few, many] = [4, 40].map(|lines| {
            let lines = (0..lines).map(|_| node(column(), vec![words()])).collect();
            let wide = node(row(FlexWrap::Wrap), vec![node(item.clone(), lines)]);
            let below = node(row(wrap), vec![words()]);
            let tree = node(wide_column(300.), vec![wide, below]);
            let edits = [1, 2, 1, 2].map(|words| Edit::Text(4, words));
            let [work, _] = assert_fresh(tree, &edits);
            work[1..].to_vec()
        });
        assert_eq!(few, many);
    }
}

/// The last item leaves the grid to the general solver, which measures each card before it lays
/// it out, and each box of a percentage height in it. The fast path answers both questions, so an
/// edit costs less than the first layout.
#[test]
fn an_edit_below_a_grid_of_the_general_solver_measures_on_the_fast_path() {
    let words = || text(style(Display::Block), 2);
    let filled = || BoxStyle {
        size: [LengthValue::Auto, LengthValue::Percent(1.)],
        ..flex(FlexDirection::Column)
    };
    for depth in 1..5 {
        let card = || (0..depth).fold(words(), |inside, _| node(filled(), vec![inside, words()]));
        let mut cards = grid(Display::Grid, 2);
        cards.grid.columns = vec![GridTrackSize::Length(px(150.)); 2];
        let mut last = style(Display::Block);
        last.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
        let page = block(vec![node(cards, vec![card(), card(), text(last, 1)])]);
        let at = depth + 2;
        let edits = [Edit::Text(at, 30), Edit::Text(at, 2), Edit::Text(at, 40)];
        let [work, _] = assert_fresh(page, &edits);
        assert!(
            work[1..].iter().all(|edit| *edit < work[0]),
            "{depth}: {work:?}"
        );
    }
}

/// One turn edits a text of a card and stretches the card, which was as tall as its content. The
/// grid measures the card again as it was laid out before, and lays it out at the row's height.
/// Its half as tall box answers there as before, whatever it holds, but not where it is measured.
#[test]
fn a_box_in_a_card_records_what_the_card_asks_where_it_is_measured() {
    let words = |n| text(style(Display::Block), n);
    let mut half = style(Display::Block);
    half.min_size[1] = LengthValue::Percent(0.5);
    let mut last = style(Display::Block);
    last.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
    let mut cards = grid(Display::Grid, 2);
    cards.grid.columns = vec![GridTrackSize::Length(px(150.)); 2];
    let mut start = cards.clone();
    start.align_items = AlignItems::FlexStart;
    let card = node(
        flex(FlexDirection::Column),
        vec![words(4), node(half, vec![words(9), words(2)])],
    );
    let page = block(vec![node(start, vec![card, words(40), text(last, 1)])]);
    let edits = [
        Edit::Text(7, 90),
        Edit::AtOnce(vec![
            Edit::Style(1, cards),
            Edit::Text(3, 16),
            Edit::Text(7, 1),
        ]),
        Edit::Text(6, 5),
        Edit::Text(5, 3),
        Edit::Text(6, 1),
        Edit::Text(3, 9),
        Edit::Text(5, 30),
    ];
    assert_fresh(page, &edits);
}

/// A card that grows is measured and then laid out at a given height, so an edit in it asks it
/// both. Of a long list in it, each asks only the text that changed.
#[cfg(debug_assertions)]
#[test]
fn an_edit_in_a_card_asked_twice_asks_no_other_text_of_a_list() {
    let words = |n| text(style(Display::Block), n);
    let asked = [40, 80].map(|lines| {
        let list = block((0..lines).map(|_| words(2)).collect());
        let (mut page, mut card) = (flex(FlexDirection::Column), flex(FlexDirection::Column));
        page.size[1] = px(4000.);
        card.flex_grow = 1.;
        let card = node(card, vec![words(1), list, words(3)]);
        let page = block(vec![node(page, vec![card, words(3)])]);
        assert_fresh(page, &[9, 30, 9, 2, 12, 1].map(|n| Edit::Text(10, n)));
        QUESTIONS.take()
    });
    assert_eq!(asked[0], asked[1]);
}

/// A card is measured and then laid out at the height of its row. The edit after one of the box
/// in it asks no more of that box: the rows that the measurement found are of no layout.
#[cfg(debug_assertions)]
#[test]
fn a_measured_card_leaves_no_rows_to_its_layout() {
    let words = |n| text(style(Display::Block), n);
    let mut half = style(Display::Block);
    half.min_size[1] = LengthValue::Percent(0.5);
    let mut last = style(Display::Block);
    last.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
    let mut cards = grid(Display::Grid, 2);
    cards.grid.columns = vec![GridTrackSize::Length(px(150.)); 2];
    let card = node(
        flex(FlexDirection::Column),
        vec![words(4), node(half, vec![words(9), words(2)])],
    );
    let page = block(vec![node(cards, vec![card, words(40), text(last, 1)])]);
    assert_fresh(page, &[Edit::Text(6, 5), Edit::Text(3, 6)]);
    let asked = QUESTIONS.take();
    assert!(asked[2] < asked[1] / 2, "{asked:?}");
}

/// A box of its card's full height is as tall as its text where the card is measured, and as the
/// row where it is laid out. It holds what both asked, so the row follows the text.
#[test]
fn a_row_follows_the_text_of_a_box_of_full_height() {
    let words = |n| text(style(Display::Block), n);
    let mut last = style(Display::Block);
    last.min_size[1] = LengthValue::Keyword(SizeKeyword::MinContent);
    let mut full = style(Display::Block);
    full.size[1] = LengthValue::Percent(1.);
    let mut cards = grid(Display::Grid, 2);
    cards.grid.columns = vec![GridTrackSize::Length(px(150.)); 2];
    let card = block(vec![node(full, vec![words(9)])]);
    let page = block(vec![node(cards, vec![card, words(1), text(last, 1)])]);
    assert_fresh(page, &[Edit::Text(4, 30), Edit::Text(4, 2)]);
}

#[test]
fn texts_that_change_in_the_first_and_last_row_leave_the_other_rows_alone() {
    let rows = 20;
    let mut list = grid(Display::Grid, 3);
    list.grid.rows = vec![GridTrackSize::Length(px(50.)); rows];
    let mut start = style(Display::Block);
    start.grid_item.align_self = GridAlignment::Standard(AlignSelf::Start);
    let words = |n: i32| text(style(Display::Block), -n);
    let row = || [node(start.clone(), vec![words(5)]), words(1), words(1)];
    let items: Vec<_> = (0..rows).flat_map(|_| row()).collect();
    let (first, last) = (3, 4 * rows - 1);
    let edits = [1, 5, 2]
        .map(|words| Edit::AtOnce(vec![Edit::Text(first, -words), Edit::Text(last, -words)]));
    let [work, _] = assert_fresh(block(vec![node(list, items)]), &edits);
    assert!(work[1..].iter().all(|&work| work <= 40), "{work:?}");
}
