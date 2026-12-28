//! Flex and grid containers in a block that gain their first box and lose it again.
use super::*;

/// 0 page > { 1 line, 2 the container, 3 line }
#[test]
fn an_empty_container_in_a_block_gains_and_loses_a_box() {
    let line = || node(sized(LengthValue::Auto, px(10.)), vec![]);
    let page = |width| BoxStyle {
        size: [px(width), LengthValue::Auto],
        ..style(Display::Block)
    };
    for display in [Display::Flex, Display::Grid, Display::GridLanes] {
        let empty = node(style(display), vec![]);
        let edits = [
            Edit::Add(2, sized(px(40.), px(25.))),
            Edit::Style(0, page(280.)),
            Edit::Remove(4),
            Edit::Style(0, page(300.)),
            Edit::Add(2, sized(LengthValue::Percent(0.5), px(5.))),
        ];
        assert_fresh(node(page(300.), vec![line(), empty, line()]), &edits);
    }
}

/// What an edit gives an empty grid can size it, and with it the box around it. Each is given
/// and taken away again, in each place that reads a width or a height of what is in it.
#[test]
fn an_empty_grid_follows_what_it_is_given_later() {
    let with = |mut s: BoxStyle, change: &dyn Fn(&mut BoxStyle)| {
        change(&mut s);
        s
    };
    let track = |size: f32| GridTrackSize::Length(px(size));
    let fitted = |s: &mut BoxStyle| s.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
    let absolute = |s: &mut BoxStyle| s.position = Position::Absolute;
    let start = |s: &mut BoxStyle| s.align_self = AlignSelf::FlexStart;
    let shrunk = |s: &mut BoxStyle| s.min_size[0] = px(0.);
    let block = || style(Display::Block);
    let places: [(BoxStyle, &dyn Fn(&mut BoxStyle)); 8] = [
        (block(), &|_| {}),
        (with(block(), &fitted), &|_| {}),
        (
            with(block(), &|s| s.position = Position::Relative),
            &absolute,
        ),
        (flex(FlexDirection::Row), &shrunk),
        (flex(FlexDirection::Row), &start),
        (column(), &|_| {}),
        (column(), &start),
        (style(Display::Grid), &|_| {}),
    ];
    let changes: [&dyn Fn(&mut BoxStyle); 7] = [
        &|s| s.grid.columns = vec![track(40.)],
        &|s| s.grid.columns = vec![GridTrackSize::Auto],
        &|s| s.grid.rows = vec![track(20.)],
        &|s| {
            s.grid.columns = vec![track(40.), track(50.)];
            s.gap = [px(5.); 2];
        },
        &|s| {
            s.grid.columns = vec![track(40.)];
            (s.aspect_ratio, s.size[1]) = (Some(AspectRatio::new(2., 1.)), px(10.));
        },
        &|s| (s.display, s.grid.columns) = (Display::GridLanes, vec![track(40.)]),
        &|s| s.display = Display::Block,
    ];
    for (around, place) in places {
        let plain = with(style(Display::Grid), place);
        let edits: Vec<_> = (changes.iter())
            .flat_map(|change| [with(plain.clone(), change), plain.clone()])
            .map(|s| Edit::Style(2, s))
            .collect();
        let page = sized(px(300.), LengthValue::Auto);
        let tree = node(page, vec![node(around, vec![node(plain, vec![])])]);
        assert_fresh(tree, &edits);
    }
}
