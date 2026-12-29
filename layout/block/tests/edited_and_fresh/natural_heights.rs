//! Images in a row or a column that is given a height and loses it.
use super::images::{drawing, loaded, UNLOADED};
use super::*;

/// The source of an image that takes the height it is given for its natural one.
pub const TAKING: i32 = 3_000_000;

pub struct Taking;
impl MeasureLeaf for Taking {
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        let natural = [units(40), units(30)];
        let size = [0, 1].map(|axis| known[axis].unwrap_or(natural[axis]));
        Ok(LeafMetrics::fixed(size))
    }
}

fn image(source: i32) -> Node {
    let sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let style = BoxStyle {
        leaf_sizing: sizing,
        ..style(Display::Block)
    };
    Node(style, source, vec![])
}

#[test]
fn an_image_is_as_high_as_in_a_fresh_layout_once_its_container_loses_its_height() {
    let auto = LengthValue::Auto;
    let heights = [px(24.), auto, LengthValue::Percent(0.5), px(50.)];
    let limits = [(auto, auto), (px(24.), auto), (auto, px(24.))];
    let all = heights.map(|h| limits.map(|l| (h, l))).concat();
    for direction in [FlexDirection::Row, FlexDirection::Column] {
        for align_items in [AlignItems::Stretch, AlignItems::FlexStart] {
            let container = |(height, (min, max))| BoxStyle {
                align_items,
                size: [auto, height],
                min_size: [auto, min],
                max_size: [auto, max],
                ..flex(direction)
            };
            for source in [loaded(4, 3), UNLOADED, drawing(4, 3)] {
                for (&from, &to) in all.iter().flat_map(|a| all.iter().map(move |b| (a, b))) {
                    let row = node(container(from), vec![image(source)]);
                    let tree = node(sized(auto, px(100.)), vec![block(vec![row])]);
                    let edits = [to, from].map(|s| Edit::Style(2, container(s)));
                    assert_fresh(tree, &edits);
                }
            }
        }
    }
}

/// A kept answer serves every height, so it must not depend on the one it was asked with.
#[test]
#[cfg(debug_assertions)]
#[should_panic(expected = "keeps_natural_height")]
fn an_image_that_takes_a_given_height_for_its_natural_one_is_found() {
    let row = BoxStyle {
        size: [LengthValue::Auto, px(24.)],
        ..flex(FlexDirection::Row)
    };
    let tree = block(vec![node(row, vec![image(TAKING)])]);
    turns(&in_width(320), &tree, &[], Lay::Fresh);
}

/// A first layout keeps, of a box in a column that holds an answer of the general solver, that
/// nothing in it changes at its content height. Each edit puts something in that can, or changes
/// an image or a text beside it, which leaves what is kept.
#[test]
fn a_box_in_a_column_follows_what_edits_make_of_the_boxes_in_it() {
    let auto = LengthValue::Auto;
    let boxed = |s| node(s, vec![text(style(Display::Block), 12)]);
    // The fast path declines a row that aligns an item at its last baseline.
    let last = BoxStyle {
        align_self: AlignSelf::LastBaseline,
        ..style(Display::Block)
    };
    let inside = vec![
        boxed(last),
        boxed(style(Display::Block)),
        image(loaded(4, 3)),
    ];
    let starts = BoxStyle {
        align_items: AlignItems::FlexStart,
        ..flex(FlexDirection::Row)
    };
    let item = node(flex(FlexDirection::Column), vec![node(starts, inside)]);
    let column = node(
        flex(FlexDirection::Column),
        vec![item, text(style(Display::Block), 3)],
    );
    let wraps = BoxStyle {
        flex_wrap: FlexWrap::Wrap,
        max_size: [auto, px(30.)],
        ..flex(FlexDirection::Column)
    };
    let vertical = BoxStyle {
        writing: Writing {
            mode: WritingMode::VerticalRl,
            ..Default::default()
        },
        ..style(Display::Block)
    };
    let limited = BoxStyle {
        max_size: [auto, px(8.)],
        ..style(Display::Block)
    };
    let page = |width| Edit::Style(0, sized(px(width), auto));
    let tree = node(sized(px(300.), auto), vec![column]);
    for edit in [
        Edit::Text(8, loaded(3, 6)),
        Edit::Text(8, UNLOADED),
        Edit::Text(7, 40),
        Edit::Style(6, wraps),
        Edit::Style(6, vertical),
        Edit::Style(6, limited),
    ] {
        let plain = Edit::Style(6, style(Display::Block));
        assert_fresh(
            tree.clone(),
            &[page(200.), edit, page(280.), plain, page(180.)],
        );
    }
}
