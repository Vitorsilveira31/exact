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
