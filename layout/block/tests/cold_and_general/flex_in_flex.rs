//! Flex containers that are items of one: the inner takes its box from the outer.
use super::*;

/// `wide` and `high` are the sizes of the inner container, `limit` its limits.
fn inner(box_sizing: BoxSizing, [wide, high]: [LengthValue; 2], limit: LengthValue) -> Node {
    let mut inner = style(Display::Flex);
    inner.box_sizing = box_sizing;
    inner.size = [wide, high];
    inner.min_size = [limit, limit];
    inner.max_size = [LengthValue::Percent(0.75), LengthValue::Percent(0.6)];
    inner.padding = [LengthValue::Percent(0.05), px(3.), limit, px(1.)];
    inner.flex_wrap = FlexWrap::Wrap;
    node(inner, vec![text(style(Display::Block))])
}

/// Percentages of the inner container's width are of the outer's 200px, and those of its height
/// of the 100px. With `box-sizing: content-box` the padding is added: 100 + 4 and 50 + 10 + 20.
#[test]
fn an_inner_containers_percentages_are_of_the_outer() {
    let half = LengthValue::Percent(0.5);
    for (box_sizing, expected) in [
        (BoxSizing::BorderBox, [0., 0., 100., 50.]),
        (BoxSizing::ContentBox, [0., 0., 104., 80.]),
    ] {
        let mut outer = style(Display::Flex);
        outer.size = [px(200.), px(100.)];
        let mut inside = style(Display::Flex);
        inside.box_sizing = box_sizing;
        inside.size = [half, half];
        inside.padding = [
            LengthValue::Percent(0.05),
            px(3.),
            LengthValue::Percent(0.1),
            px(1.),
        ];
        assert_boxes(
            node(outer, vec![node(inside, vec![])]),
            &[[0., 0., 200., 100.], expected],
        );
    }
}

/// The inner container beside a text, in rows and columns with and without a height, and in the
/// area of a grid, whose percentages are of the area. A vertical one is the general solver's.
#[test]
fn an_inner_containers_box_is_the_same_on_every_path() {
    let calculated = calculations(&mut CalcTable::default())[0];
    let sizes = [LengthValue::Auto, LengthValue::Percent(0.5), px(70.)];
    for case in 0..2 * 3 * 3 * 3 * 2 * 2 * 4 {
        let mut rest = case;
        let mut next = |n: usize| {
            let at = rest % n;
            rest /= n;
            at
        };
        let box_sizing = [BoxSizing::BorderBox, BoxSizing::ContentBox][next(2)];
        let size = [sizes[next(3)], sizes[next(3)]];
        let limit = [px(0.), LengthValue::Percent(0.1), calculated][next(3)];
        let mut item = inner(box_sizing, size, limit);
        let mut outer = style(Display::Flex);
        outer.flex_direction = [FlexDirection::Row, FlexDirection::Column][next(2)];
        outer.size = [px(200.), [LengthValue::Auto, px(150.)][next(2)]];
        let around = next(4);
        if around == 1 {
            item.0.align_self = AlignSelf::Center;
        }
        if around == 3 {
            item.0.writing.mode = WritingMode::VerticalRl;
        }
        let mut root = node(outer, vec![item, text(style(Display::Block))]);
        if around == 2 {
            root.0.size[0] = LengthValue::Auto;
            root = node(columns(Display::Grid, &[120., 90.]), vec![root]);
        }
        let general = boxes(&solve(&root, 1));
        assert_eq!(boxes(&solve(&root, u32::MAX)), general, "cold, {case}");
        assert_eq!(boxes(&solve_in_turn(&root)), general, "turn, {case}");
    }
}
