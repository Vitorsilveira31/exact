//! Vertical text around which a height becomes definite, or stops being so.
use super::*;

const HALF: LengthValue = LengthValue::Percent(0.5);

fn vertical(mut s: BoxStyle) -> BoxStyle {
    s.writing.mode = WritingMode::VerticalRl;
    s
}

fn aligned(mut s: BoxStyle, align: AlignItems) -> BoxStyle {
    s.align_items = align;
    s
}

fn block() -> BoxStyle {
    style(Display::Block)
}

/// A block in a block, around `container` with one `item` of vertical text at half the height.
fn page(container: BoxStyle, item: BoxStyle, words: i32) -> Node {
    let half = text(vertical(sized(HALF, LengthValue::Auto)), words);
    let container = node(container, vec![node(item, vec![half])]);
    node(block(), vec![node(block(), vec![container])])
}

/// A row stretches its item to a definite height. A column gives it the height of its content.
#[test]
fn a_row_with_vertical_text_becomes_a_column() {
    let full = sized(LengthValue::Auto, LengthValue::Percent(1.));
    let grows = BoxStyle {
        flex_grow: 1.,
        ..full.clone()
    };
    let centered = BoxStyle {
        align_self: AlignSelf::Center,
        ..sized(px(100.), LengthValue::Auto)
    };
    let mut capped = full;
    capped.max_size = [LengthValue::Percent(0.25), px(50.)];
    let items = [
        (grows, 1),
        (centered, 1),
        (sized(px(100.), HALF), 1),
        (capped, 5),
        (block(), 1),
    ];
    for (item, words) in items {
        let [row, column] = [FlexDirection::Row, FlexDirection::Column].map(flex);
        for start in [&row, &column] {
            let turns = [&column, &row, &column].map(|s| Edit::Style(2, s.clone()));
            assert_fresh(page(start.clone(), item.clone(), words), &turns);
        }
    }
}

#[test]
fn a_row_with_vertical_text_starts_and_stops_stretching_its_item() {
    let row = || flex(FlexDirection::Row);
    let start = || Edit::Style(2, aligned(row(), AlignItems::FlexStart));
    let stretch = || Edit::Style(2, row());
    let item = sized(px(100.), LengthValue::Auto);
    assert_fresh(
        page(block(), item.clone(), 1),
        &[start(), stretch(), start()],
    );
    assert_fresh(page(row(), item, 1), &[start(), stretch()]);
}

/// A row in a column has the height of its content. The text beside the vertical one changes it.
#[test]
fn the_height_of_a_row_in_a_column_is_no_basis_for_vertical_text() {
    let words = |n| text(block(), n);
    let row = |item, first, second| {
        let row = node(
            flex(FlexDirection::Row),
            vec![node(item, vec![first, second])],
        );
        node(block(), vec![node(flex(FlexDirection::Column), vec![row])])
    };
    let half = || vertical(sized(HALF, LengthValue::Auto));
    let quarter = sized(px(100.), LengthValue::Percent(0.25));
    let edits = [
        Edit::Style(4, half()),
        Edit::Style(3, quarter),
        Edit::Text(5, 1),
    ];
    assert_fresh(row(block(), words(1), words(5)), &edits);

    let mut item = sized(HALF, LengthValue::Auto);
    item.align_self = AlignSelf::Baseline;
    let item = node(item, vec![text(vertical(block()), 3), text(half(), 1)]);
    let column = node(flex(FlexDirection::Column), vec![node(block(), vec![item])]);
    let edits = [
        Edit::Style(2, flex(FlexDirection::Row)),
        Edit::Style(4, block()),
    ];
    assert_fresh(node(block(), vec![column]), &edits);
}

/// Vertical text without a percentage breaks its lines at a definite height too.
#[test]
fn a_row_starts_and_stops_stretching_a_row_around_vertical_text() {
    let row = || flex(FlexDirection::Row);
    let narrow = BoxStyle {
        size: [px(40.), LengthValue::Auto],
        max_size: [LengthValue::Auto, px(90.)],
        ..row()
    };
    for align in [AlignItems::Center, AlignItems::Baseline] {
        let start = || aligned(row(), align);
        let item = node(block(), vec![text(vertical(block()), 3)]);
        let page = node(
            block(),
            vec![node(start(), vec![node(narrow.clone(), vec![item])])],
        );
        let edits = [row(), start(), row()].map(|s| Edit::Style(1, s));
        assert_fresh(page, &edits);
    }
}
