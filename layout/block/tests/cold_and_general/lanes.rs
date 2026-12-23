//! Grid lanes against Chromium's boxes.
use super::*;

/// Chromium gives lanes without items no height for their rows, whether these are fixed or
/// sized again at the height they give, as flexible and percentage rows are.
#[test]
fn row_lanes_without_items_have_no_height() {
    let percent = GridTrackSize::Length(LengthValue::Percent(0.2));
    let fixed = GridTrackSize::Length(px(40.));
    for (gap, rows) in [
        (0., vec![fixed.clone()]),
        (0., vec![GridTrackSize::Fr(0.5), fixed.clone()]),
        (8., vec![GridTrackSize::Fr(0.5), GridTrackSize::Fr(1.)]),
        (5., vec![percent, fixed]),
    ] {
        let mut lanes = style(Display::GridLanes);
        lanes.gap[1] = px(gap);
        lanes.grid.rows = rows;
        assert_boxes(node(lanes.clone(), vec![]), &[[0., 0., 320., 0.]]);
        lanes.min_size[1] = px(10.);
        assert_boxes(node(lanes.clone(), vec![]), &[[0., 0., 320., 10.]]);
        lanes.size[1] = px(32.);
        assert_boxes(node(lanes.clone(), vec![]), &[[0., 0., 320., 32.]]);
        lanes.max_size[1] = LengthValue::Keyword(SizeKeyword::MaxContent);
        assert_boxes(node(lanes, vec![]), &[[0., 0., 320., 10.]]);
    }
}

/// The rows still have their sizes for an absolute child: a `50%` row is half of the 15px
/// that the rows make first, so the fourth line is at 22.5px.
#[test]
fn row_lanes_without_items_place_absolute_boxes_in_their_rows() {
    let mut lanes = style(Display::GridLanes);
    lanes.position = Position::Relative;
    lanes.grid.rows = vec![
        GridTrackSize::Fr(1.),
        GridTrackSize::Length(LengthValue::Percent(0.5)),
        GridTrackSize::Length(px(15.)),
    ];
    let mut child = style(Display::Block);
    child.position = Position::Absolute;
    child.grid_item.placement[1][0] = GridLine::Line(4);
    assert_boxes(
        node(lanes, vec![node(child, vec![])]),
        &[[0., 0., 320., 0.], [0., 22.5, 0., 0.]],
    );
}

/// Lanes align what they hold, past the gap after it: an item of -7px and a 4px gap leave
/// 48px of 44px, and nothing of an automatic height, which is not negative.
#[test]
fn lanes_align_items_with_negative_margins() {
    let place = |height, content, item: AlignItems, margin: [f32; 2], y| {
        let mut lanes = style(Display::GridLanes);
        lanes.size[1] = height;
        lanes.gap[1] = px(4.);
        lanes.align_content = content;
        lanes.grid_container.align_items = match item {
            AlignItems::FlexEnd => GridAlignment::Standard(AlignSelf::End),
            _ => GridAlignment::Standard(AlignSelf::Normal),
        };
        let mut child = style(Display::Block);
        [child.margin[0], child.margin[2]] = margin.map(px);
        let height = if height == LengthValue::Auto { 0. } else { 44. };
        assert_boxes(
            node(lanes, vec![node(child, vec![])]),
            &[[0., 0., 320., height], [0., y, 320., 0.]],
        );
    };
    let (own, auto) = (px(44.), LengthValue::Auto);
    use AlignItems::{FlexEnd, Stretch};
    place(own, AlignContent::FlexEnd, Stretch, [-7., 0.], 41.);
    place(own, AlignContent::Center, Stretch, [0., -7.], 24.);
    place(own, AlignContent::FlexEnd, Stretch, [-3., 0.], 44.);
    place(auto, AlignContent::Stretch, FlexEnd, [0., -7.], 0.);
    place(auto, AlignContent::Stretch, FlexEnd, [0., -4.], 0.);
}
