//! Edits of grids of automatic width in a row.
use super::*;

/// 0 page > 1 row > { 2 box, 3 grid > 4 text, 5 grid > 6 text }
#[test]
fn a_row_follows_the_content_and_the_columns_of_its_grids() {
    use GridTrackSize::{Auto, Fr, Length, MinContent, MinMax};
    let page = |width| sized(px(width), LengthValue::Auto);
    let with = |columns: Vec<GridTrackSize>| {
        let mut grid = style(Display::Grid);
        grid.grid.columns = columns;
        grid
    };
    let columns = [
        vec![],
        vec![Auto; 2],
        vec![Fr(1.)],
        vec![MinMax(Box::new((MinContent, Auto)))],
        vec![Length(px(40.)), Fr(1.)],
    ];
    for width in [300., 100.] {
        for first in &columns {
            let words = || vec![text(style(Display::Block), 3)];
            let grid = || node(with(first.clone()), words());
            let small = node(sized(px(25.), px(15.)), vec![]);
            let row = node(flex(FlexDirection::Row), vec![small, grid(), grid()]);
            let mut edits = vec![
                Edit::Text(4, 1),
                Edit::Text(6, 5),
                Edit::Style(0, page(150.)),
                Edit::Text(4, 4),
                Edit::Style(0, page(width)),
            ];
            for next in columns.iter().filter(|&next| next != first) {
                edits.push(Edit::Style(3, with(next.clone())));
                edits.push(Edit::Text(4, 3 + edits.len() as i32 % 2));
            }
            assert_fresh(node(page(width), vec![row]), &edits);
        }
    }
}

/// 0 page > 1 grid > 2 item > 3 grid > 4 square. Whether the square takes its width from the row
/// depends on styles of the item and of the grid in it.
#[test]
fn an_item_follows_a_grid_whose_minimum_height_begins_or_ceases_to_count() {
    let full = LengthValue::Percent(1.);
    let mut outer = sized(LengthValue::Auto, px(60.));
    outer.display = Display::Grid;
    outer.justify_content = JustifyContent::FlexStart;
    let mut inner = style(Display::Grid);
    inner.min_size[1] = full;
    let change = |of: &BoxStyle, change: fn(&mut BoxStyle)| {
        let mut s = of.clone();
        change(&mut s);
        s
    };
    let row = flex(FlexDirection::Row);
    let items = [
        row.clone(),
        change(&row, |s| s.flex_wrap = FlexWrap::Wrap),
        style(Display::Grid),
        style(Display::Block),
        flex(FlexDirection::Column),
    ];
    let inners = [
        change(&inner, |s| s.size[1] = px(30.)),
        change(&inner, |s| {
            s.size[1] = px(30.);
            s.align_self = AlignSelf::Center;
        }),
        change(&inner, |s| s.align_self = AlignSelf::Center),
        change(&inner, |s| s.size[1] = LengthValue::Percent(1.)),
        change(&inner, |s| s.min_size[1] = LengthValue::Auto),
        inner.clone(),
    ];
    for item in &items {
        let mut edits = vec![];
        for item in items.iter().chain([item]) {
            edits.push(Edit::Style(2, item.clone()));
            edits.extend(inners.iter().map(|s| Edit::Style(3, s.clone())));
        }
        let mut square = style(Display::Block);
        square.aspect_ratio = Some(AspectRatio::new(1., 1.));
        let square = node(square, vec![]);
        let item = node(item.clone(), vec![node(inner.clone(), vec![square])]);
        let page = node(style(Display::Block), vec![node(outer.clone(), vec![item])]);
        assert_fresh(page, &edits);
    }
}

/// 0 page > 1 grid > 2 row > 3 box > 4 grid > 5 square. The row is 60px high in each style of the
/// outer grid, but is known before its items are sized only if it has a length. A row of 120px is
/// given the same size either way, so its kept layout must say when the height became known, also
/// beside what else is rare about a vertical container.
#[test]
fn a_flex_container_follows_when_the_height_of_its_row_becomes_known() {
    let mut late = sized(LengthValue::Auto, px(60.));
    late.display = Display::Grid;
    late.justify_content = JustifyContent::FlexStart;
    let mut known = late.clone();
    known.grid.rows = vec![GridTrackSize::Length(px(60.))];
    let mut inner = style(Display::Grid);
    inner.min_size[1] = LengthValue::Percent(1.);
    let mut square = style(Display::Block);
    square.aspect_ratio = Some(AspectRatio::new(1., 1.));
    let rows = [
        (
            FlexDirection::Row,
            WritingMode::HorizontalTb,
            LengthValue::Auto,
        ),
        (FlexDirection::Row, WritingMode::HorizontalTb, px(120.)),
        (
            FlexDirection::Column,
            WritingMode::VerticalRl,
            LengthValue::Auto,
        ),
    ];
    for (direction, mode, width) in rows {
        for around in [style(Display::Block), flex(FlexDirection::Column)] {
            let grid = node(inner.clone(), vec![node(square.clone(), vec![])]);
            let mut row = flex(direction);
            row.size[0] = width;
            row.writing.mode = mode;
            let row = node(row, vec![node(around, vec![grid])]);
            let page = node(style(Display::Block), vec![node(late.clone(), vec![row])]);
            let edits = [&known, &late, &known].map(|s| Edit::Style(1, s.clone()));
            assert_fresh(page, &edits);
        }
    }
}
