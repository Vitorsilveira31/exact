//! Edits in rows that align their items at a baseline.
use super::*;

/// A block of the padding `top`, ten in all, around a text and a list.
fn entry(top: f32) -> BoxStyle {
    BoxStyle {
        padding: [px(top), px(0.), px(10. - top), px(0.)],
        ..style(Display::Block)
    }
}

fn entries(align_items: AlignItems) -> Node {
    let words = |n| text(style(Display::Block), n);
    let list = || block((0..10).map(|_| block(vec![words(1)])).collect());
    let one = || node(entry(5.), vec![words(1), list()]);
    let row = BoxStyle {
        align_items,
        ..flex(FlexDirection::Row)
    };
    let row = node(row, (0..3).map(|_| one()).collect());
    node(wide_column(300.), vec![row, words(3)])
}
/// The first entry, its text and the last text of its list.
const FIRST: [usize; 3] = [2, 3, 24];

/// The baselines of the other items stay, so only their places change.
#[test]
fn an_item_whose_baseline_moves_at_the_same_size_moves_the_others() {
    let edits = [0., 10., 5., 0.].map(|top| Edit::Style(FIRST[0], entry(top)));
    let [cold, general] = assert_fresh(entries(AlignItems::Baseline), &edits);
    for work in [cold, general] {
        assert!(work[2..].iter().all(|w| w * 3 < work[0]), "{work:?}");
    }
}

/// An edit below the first line that keeps the item's size leaves the row as it is.
#[test]
fn an_edit_below_the_baseline_stops_at_the_item() {
    let word = |bottom| BoxStyle {
        padding: [px(0.), px(0.), px(bottom), px(0.)],
        size: [LengthValue::Auto, px(20.)],
        ..style(Display::Block)
    };
    let edits = [3., 4., 5., 6.].map(|bottom| Edit::Style(FIRST[2], word(bottom)));
    let [baseline, start] = [AlignItems::Baseline, AlignItems::FlexStart]
        .map(|align_items| assert_fresh(entries(align_items), &edits));
    assert_eq!(baseline[0][2..], start[0][2..]);
}

/// A grid in lanes keeps the layout of a box with vertical text while the text beside it changes.
/// Its lines run across those of the grid, which has none from it for the row to align.
#[test]
fn a_kept_box_of_vertical_text_gives_its_lanes_no_baseline() {
    let mut vertical = flex(FlexDirection::Row);
    vertical.writing.mode = WritingMode::VerticalRl;
    let words = |n| text(style(Display::Block), n);
    let lanes = BoxStyle {
        size: [px(240.), LengthValue::Auto],
        ..grid(Display::GridLanes, 2)
    };
    let on_a_line = BoxStyle {
        align_items: AlignItems::Baseline,
        ..flex(FlexDirection::Row)
    };
    let page = |shown: BoxStyle| {
        let lanes = node(lanes.clone(), vec![words(3), node(shown, vec![words(-2)])]);
        node(on_a_line.clone(), vec![lanes, words(-1)])
    };
    let shows = Edit::Style(3, vertical);
    assert_fresh(page(style(Display::None)), &[shows, Edit::Text(2, 6)]);
}

/// The lanes in a grid's first row stand 8px down, at the baseline of the item beside them. A row
/// below that is laid out again starts where the first row ends, not 8px below that.
#[test]
fn a_row_starts_below_an_item_moved_to_a_baseline() {
    let words = |n| text(style(Display::Block), n);
    let baseline = |mut s: BoxStyle| {
        s.grid_item.align_self = GridAlignment::Standard(AlignSelf::Baseline);
        s
    };
    let mut low = style(Display::Block);
    low.padding[0] = px(8.);
    let items = vec![
        text(baseline(low), -1),
        node(baseline(style(Display::GridLanes)), vec![words(-1)]),
        words(1),
        words(1),
    ];
    let page = node(wide_column(300.), vec![node(grid(Display::Grid, 2), items)]);
    let last = 6;
    assert_fresh(page, &[5, 1, 9, 2].map(|n| Edit::Text(last, n)));
}

/// After an edit in a long column, wrapping row or grid, only the box around the edit is laid out
/// again; a column of a given height has a path of its own. The list's first and last lines are
/// those of its first and last boxes, whose texts move here while the boxes keep their size.
#[test]
fn the_lines_of_a_kept_list_follow_its_first_and_last_boxes() {
    let mut wrapping = flex(FlexDirection::Row);
    wrapping.flex_wrap = FlexWrap::Wrap;
    let mut high = flex(FlexDirection::Column);
    high.size[1] = px(900.);
    for mut list in [
        flex(FlexDirection::Column),
        high,
        wrapping,
        grid(Display::Grid, 2),
    ] {
        list.size[0] = px(100.);
        for align_items in [AlignItems::Baseline, AlignItems::LastBaseline] {
            let words = || text(style(Display::Block), -1);
            let boxes = (0..20)
                .map(|i| {
                    let mut item = style(Display::Block);
                    if list.flex_wrap == FlexWrap::Wrap {
                        item.size[0] = px(40.);
                    }
                    // Beside the edited boxes in the grid: stretched, they tell how high their rows are.
                    let lower = i == 1 || i == 18;
                    let inside = if lower {
                        style(Display::Block)
                    } else {
                        entry(5.)
                    };
                    node(item, vec![node(inside, vec![words()])])
                })
                .collect();
            let row = BoxStyle {
                align_items,
                ..flex(FlexDirection::Row)
            };
            let page = node(row, vec![node(list.clone(), boxes), words()]);
            let moves = |at, top| Edit::Style(at, entry(top));
            let [first, last] = [3, 60];
            let edits = [
                moves(first, 0.),
                moves(last, 10.),
                Edit::AtOnce(vec![moves(first, 8.), moves(last, 2.)]),
            ];
            assert_fresh(page, &edits);
        }
    }
}
