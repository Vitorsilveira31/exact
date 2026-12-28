//! Flex items with an `order` (CSS Flexbox 1 §5.4).
use super::*;

/// One item for each `(order, width)`, 10 higher than the one before it. A width of zero makes an
/// absolute box, and a width of one a box that is not displayed.
fn items(all: &[(i32, f32)]) -> Vec<Node> {
    let one = |(i, &(order, width)): (usize, &(i32, f32))| {
        let mut s = style(Display::Block);
        s.order = order;
        s.size = [px(width), px(10. * (i + 1) as f32)];
        s.margin[1] = px(i as f32);
        if width == 0. {
            (s.position, s.size[0]) = (Position::Absolute, px(7.));
            (s.inset[0], s.inset[3]) = (px(2.), px(3.));
            return node(s, vec![]);
        } else if width == 1. {
            s.display = Display::None;
        } else {
            (s.flex_grow, s.min_size[0]) = ((i % 2) as f32, px(5.));
        }
        let mut word = style(Display::Block);
        word.leaf_sizing = LeafSizing::BlockText;
        node(s, vec![text(word)])
    };
    all.iter().enumerate().map(one).collect()
}

/// The same items with none of their orders, each where it belongs: absolute boxes last.
fn moved(all: &[(i32, f32)]) -> Vec<Node> {
    let mut placed = items(all);
    placed.sort_by_key(|Node(s, ..)| Some(s.order).filter(|_| s.position != Position::Absolute));
    let absolute = placed.partition_point(|item| item.0.position == Position::Absolute);
    placed.rotate_left(absolute);
    for item in &mut placed {
        item.0.order = 0;
    }
    placed
}

#[test]
fn items_in_their_order_lay_out_as_if_they_stood_there() {
    let lists: [&[(i32, f32)]; 7] = [
        &[(0, 60.), (-1, 40.)],
        &[(1, 60.), (0, 40.), (1, 50.), (0, 30.)],
        &[(2, 100.), (1, 120.), (0, 90.), (-1, 110.), (1, 80.)],
        &[(3, 0.), (1, 60.), (-2, 0.), (-1, 40.), (0, 50.)],
        &[(0, 60.), (-5, 1.), (-1, 40.), (2, 1.), (-1, 30.)],
        &[(5, 60.), (5, 40.)],
        &[(i32::MAX, 60.), (0, 0.), (0, 40.)],
    ];
    use FlexDirection::{Column, ColumnReverse, Row, RowReverse};
    for (n, list) in lists.into_iter().enumerate() {
        for direction in [Row, RowReverse, Column, ColumnReverse] {
            for wrap in [FlexWrap::Nowrap, FlexWrap::Wrap] {
                for align in [
                    AlignItems::Stretch,
                    AlignItems::Center,
                    AlignItems::Baseline,
                ] {
                    let mut s = style(Display::Flex);
                    s.position = Position::Relative;
                    (s.flex_direction, s.flex_wrap, s.align_items) = (direction, wrap, align);
                    let read = |tree: CanonicalTree| {
                        let baselines = tree.fragments[tree.root.0 as usize].baselines;
                        (boxes(&tree), baselines)
                    };
                    let ordered = node(s.clone(), items(list));
                    let plain = node(s, moved(list));
                    let expected = read(solve(&plain, 1));
                    for lay_out in LAYOUTS {
                        let case = (n, direction, wrap, align);
                        assert_eq!(read(lay_out(&ordered)), expected, "{case:?}");
                    }
                    // The fast path lays out both, or neither.
                    let [ordered, plain] =
                        [ordered, plain].map(|root| solve_and_charge(&root, u32::MAX).1);
                    assert_eq!(ordered, plain, "{n} {direction:?} {wrap:?} {align:?}");
                }
            }
        }
    }
}

/// The sidebar of a page stands first by its `order`.
#[test]
fn a_sidebar_with_an_order_stands_before_the_page() {
    let mut page = style(Display::Block);
    (page.flex_grow, page.size[1]) = (1., px(50.));
    let mut sidebar = style(Display::Block);
    (sidebar.order, sidebar.size[0]) = (-1, px(80.));
    assert_boxes(
        node(
            style(Display::Flex),
            vec![node(page, vec![]), node(sidebar, vec![])],
        ),
        &[
            [0., 0., 320., 50.],
            [0., 0., 80., 50.],
            [80., 0., 240., 50.],
        ],
    );
}
