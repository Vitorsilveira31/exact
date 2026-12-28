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
