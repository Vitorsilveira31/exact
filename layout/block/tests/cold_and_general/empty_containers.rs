//! Flex and grid containers without children in a block, against the boxes of Chromium, which
//! Firefox shares.
use super::*;

fn low() -> Node {
    let mut s = style(Display::Block);
    s.size[1] = px(10.);
    node(s, vec![])
}

fn with(display: Display, change: impl Fn(&mut BoxStyle)) -> BoxStyle {
    let mut s = style(display);
    change(&mut s);
    s
}

#[test]
fn an_empty_container_in_a_block_has_its_own_size() {
    let ratio = Some(AspectRatio::new(2., 1.));
    type Change = fn(&mut BoxStyle);
    let cases: [(Change, [f32; 4], f32); 9] = [
        (|_| {}, [0., 10., 320., 0.], 10.),
        (
            |s| {
                s.padding = [px(3.), px(5.), px(3.), px(5.)];
                s.border = LayoutSides {
                    top: units(1),
                    right: units(1),
                    bottom: units(1),
                    left: units(1),
                };
            },
            [0., 10., 320., 8.],
            18.,
        ),
        (
            |s| {
                (s.padding[0], s.padding[2]) = (px(3.), px(3.));
                s.min_size[1] = px(20.);
            },
            [0., 10., 320., 26.],
            36.,
        ),
        (
            |s| {
                (s.padding[0], s.padding[2]) = (px(9.), px(9.));
                (s.size[1], s.max_size[1]) = (px(40.), px(5.));
            },
            [0., 10., 320., 23.],
            33.,
        ),
        (
            |s| s.size[1] = LengthValue::Percent(0.5),
            [0., 10., 320., 0.],
            10.,
        ),
        (
            |s| (s.margin[0], s.margin[2]) = (px(10.), px(20.)),
            [0., 20., 320., 0.],
            40.,
        ),
        (
            |s| (s.margin[0], s.margin[2]) = (px(-4.), px(-3.)),
            [0., 6., 320., 0.],
            3.,
        ),
        (
            |s| {
                (s.margin[1], s.margin[3]) = (LengthValue::Auto, LengthValue::Auto);
                (s.size[0], s.min_size[1]) = (px(50.), px(5.));
            },
            [135., 10., 50., 5.],
            15.,
        ),
        (|s| s.gap = [px(9.), px(9.)], [0., 10., 320., 0.], 10.),
    ];
    let page = |s: BoxStyle| node(style(Display::Block), vec![low(), node(s, vec![]), low()]);
    let check = |s: BoxStyle, container: [f32; 4], next: f32| {
        let last = [0., next, 320., 10.];
        let first = [0., 0., 320., 10.];
        assert_boxes(
            page(s),
            &[[0., 0., 320., next + 10.], first, container, last],
        );
    };
    for display in [Display::Flex, Display::Grid, Display::GridLanes] {
        for (change, container, next) in cases {
            check(with(display, change), container, next);
        }
        check(
            with(display, |s| s.aspect_ratio = ratio),
            [0., 10., 320., 160.],
            170.,
        );
        check(
            with(display, |s| {
                (s.aspect_ratio, s.max_size[1]) = (ratio, px(40.))
            }),
            [0., 10., 80., 40.],
            50.,
        );
        check(
            with(display, |s| (s.aspect_ratio, s.size[0]) = (ratio, px(60.))),
            [0., 10., 60., 30.],
            40.,
        );
    }
    let mut rows = style(Display::Grid);
    rows.grid.rows = [20., 30.].map(|h| GridTrackSize::Length(px(h))).to_vec();
    rows.gap[1] = px(4.);
    check(rows, [0., 10., 320., 54.], 64.);
    check(
        columns(Display::Grid, &[40., 50.]),
        [0., 10., 320., 0.],
        10.,
    );
    // The columns are the automatic minimum of a width that the ratio gives.
    for display in [Display::Grid, Display::GridLanes] {
        let mut wide = columns(display, &[40., 50.]);
        (wide.aspect_ratio, wide.size[1]) = (ratio, px(10.));
        check(wide.clone(), [0., 10., 90., 10.], 20.);
        wide.min_size[0] = px(0.);
        check(wide, [0., 10., 20., 10.], 20.);
    }
}

/// An empty container has no baseline, so a row takes that of the text after it. (Firefox makes
/// one from the container's lower edge.)
#[test]
fn an_empty_container_gives_a_block_no_baseline() {
    let mut row = style(Display::Flex);
    row.align_items = AlignItems::Baseline;
    let line = || with(Display::Block, |s| s.size = [px(200.), px(16.)]);
    let lowered = with(Display::Block, |s| s.padding[0] = px(30.));
    for display in [Display::Flex, Display::Grid] {
        let empty = with(display, |s| s.size[1] = px(6.));
        let beside = node(
            style(Display::Block),
            vec![node(empty, vec![]), text(line())],
        );
        let first = node(lowered.clone(), vec![text(line())]);
        let root = node(row.clone(), vec![first, beside]);
        for layout in LAYOUTS {
            assert_eq!(boxes(&layout(&root))[3][1], 24.);
        }
    }
}

/// The boxes beside it stay with the solver that they have without it.
#[test]
fn an_empty_container_does_not_send_its_block_another_way() {
    let page = |s: BoxStyle| {
        let inside = |_| {
            let row = with(Display::Flex, |s| s.gap[0] = px(3.));
            node(row, vec![low(), low()])
        };
        let mut all: Vec<Node> = (0..6).map(inside).collect();
        all.insert(2, node(s, vec![]));
        node(style(Display::Block), all)
    };
    let charge = |s| solve_and_charge(&page(s), u32::MAX).1;
    for display in [Display::Flex, Display::Grid, Display::GridLanes] {
        assert_eq!(charge(style(display)), charge(style(Display::Block)));
    }
}

/// `container` in a block, in one of 100px, in one as wide as its content, on its own as an
/// absolute box, as an item of a row, a column and a grid, and in a row that does not stretch it.
/// Boxes of 7 by 10 stand before and after it, except beside the absolute one.
fn places(container: &BoxStyle) -> [(Node, usize); 8] {
    let small = || node(with(Display::Block, |s| s.size = [px(7.), px(10.)]), vec![]);
    let around = |s| {
        let inside = vec![small(), node(container.clone(), vec![]), small()];
        (node(style(Display::Block), vec![node(s, inside)]), 3)
    };
    let positioned = with(Display::Block, |s| s.position = Position::Relative);
    let mut absolute = container.clone();
    absolute.position = Position::Absolute;
    [
        around(style(Display::Block)),
        around(with(Display::Block, |s| s.size[1] = px(100.))),
        around(with(Display::Block, |s| {
            s.size[0] = LengthValue::Keyword(SizeKeyword::FitContent)
        })),
        (node(positioned, vec![node(absolute, vec![])]), 1),
        around(style(Display::Flex)),
        around(with(Display::Flex, |s| {
            s.flex_direction = FlexDirection::Column
        })),
        around(style(Display::Grid)),
        around(with(Display::Flex, |s| {
            s.align_items = AlignItems::FlexStart
        })),
    ]
}

/// Tracks that a grid is given are content without items, implicit ones and those that `auto-fit`
/// empties are not. Columns are the least width that a ratio gives, and rows give a height.
#[test]
fn only_given_tracks_give_an_empty_grid_a_size() {
    use GridTrackSize::{Auto, Fr, Length};
    let repeat = |size, fit| GridAutoRepeat {
        at: 0,
        tracks: vec![Length(px(size))],
        fit,
    };
    let check = |container: BoxStyle, sizes: [[f32; 2]; 8]| {
        for ((root, at), expected) in places(&container).into_iter().zip(sizes) {
            for layout in LAYOUTS {
                let [_, _, width, height] = boxes(&layout(&root))[at];
                assert_eq!([width, height], expected, "{:?}", container.grid);
            }
        }
    };
    for display in [Display::Grid, Display::GridLanes] {
        let columns: [(&dyn Fn(&mut BoxStyle), f32); 7] = [
            (&|_| {}, 20.),
            (
                &|s| s.grid.columns = vec![Length(px(40.)), Length(px(50.))],
                90.,
            ),
            (&|s| s.grid.columns = vec![Auto, Length(px(30.))], 30.),
            (&|s| s.grid.columns = vec![Fr(1.), Length(px(30.))], 30.),
            (
                &|s| s.grid_container.auto_repeat[0] = Some(repeat(40., false)),
                40.,
            ),
            (
                &|s| s.grid_container.auto_repeat[0] = Some(repeat(40., true)),
                20.,
            ),
            (
                &|s| s.grid_container.auto_tracks[0] = vec![Length(px(40.))],
                20.,
            ),
        ];
        for (change, width) in columns {
            let mut container = with(display, change);
            container.aspect_ratio = Some(AspectRatio::new(2., 1.));
            container.size[1] = px(10.);
            // A column stretches it.
            check(
                container,
                [0, 1, 2, 3, 4, 5, 6, 7].map(|at| [if at == 5 { 320. } else { width }, 10.]),
            );
        }
        let rows: [(&dyn Fn(&mut BoxStyle), f32); 6] = [
            (&|_| {}, 0.),
            (
                &|s| s.grid.rows = vec![Length(px(20.)), Length(px(30.))],
                55.,
            ),
            (&|s| s.grid.rows = vec![Fr(1.)], 0.),
            (
                &|s| s.grid_container.auto_repeat[1] = Some(repeat(20., false)),
                20.,
            ),
            (
                &|s| s.grid_container.auto_repeat[1] = Some(repeat(20., true)),
                0.,
            ),
            (
                &|s| s.grid_container.auto_tracks[1] = vec![Length(px(20.))],
                0.,
            ),
        ];
        for (change, height) in rows {
            let mut container = with(display, change);
            container.gap = [px(5.); 2];
            // Rows give grid lanes no height. A row stretches the container to 10px.
            let height = if display == Display::Grid { height } else { 0. };
            let widths = [320., 320., 7., 0., 0., 320., 320., 0.];
            let mut sizes = widths.map(|width| [width, height]);
            sizes[4][1] = height.max(10.);
            check(container, sizes);
        }
    }
}
