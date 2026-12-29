//! What a grid reads of the height around it.
use super::*;

/// Only the grid's own percentages can refer to the height around it (CSS Sizing 3 §5.2). Rows,
/// gaps, alignment and the items refer to the height that the grid itself gets, so a question
/// without the height around it has the same answer.
#[test]
fn a_grid_without_percentages_ignores_the_height_around_it() {
    let half = LengthValue::Percent(0.5);
    let row = |track: GridTrackSize| vec![track, GridTrackSize::Auto];
    let grids: [(&str, bool, &dyn Fn(&mut BoxStyle)); 12] = [
        ("automatic rows", true, &|_| ()),
        ("flexible rows", true, &|s| {
            s.grid.rows = row(GridTrackSize::Fr(1.))
        }),
        ("percentage rows", false, &|s| {
            s.grid.rows = row(GridTrackSize::Length(half))
        }),
        ("implicit percentage rows", false, &|s| {
            s.grid_container.auto_tracks[1] = vec![GridTrackSize::Length(half)]
        }),
        ("a percentage gap", false, &|s| s.gap[1] = half),
        ("centered rows", true, &|s| {
            s.align_content = AlignContent::Center
        }),
        ("spread rows", true, &|s| {
            s.align_content = AlignContent::SpaceBetween
        }),
        ("rows at the end", true, &|s| {
            s.align_content = AlignContent::End
        }),
        ("a percentage height", false, &|s| s.size[1] = half),
        ("a percentage minimum", false, &|s| s.min_size[1] = half),
        ("a percentage maximum", false, &|s| s.max_size[1] = half),
        ("a length", true, &|s| s.size[1] = px(90.)),
    ];
    let around = |display, height| {
        let mut s = style(display);
        s.size[1] = height;
        s
    };
    let mut column = around(Display::Flex, px(200.));
    column.flex_direction = FlexDirection::Column;
    let containers = [
        around(Display::Block, px(200.)),
        around(Display::Block, LengthValue::Auto),
        around(Display::Flex, px(200.)),
        around(Display::Grid, px(200.)),
        column,
    ];
    for (name, ignores, edit) in grids {
        for grow in [0., 1.] {
            let mut grid = columns(Display::Grid, &[40., 60.]);
            grid.flex_grow = grow;
            edit(&mut grid);
            // A percentage that decides nothing keeps the height around the grid in its question.
            let mut keeps = grid.clone();
            keeps.inset[0] = LengthValue::Percent(0.);
            let laid_out = |container: &BoxStyle, grid: &BoxStyle| {
                let items = [half, LengthValue::Auto, LengthValue::Percent(1.)].map(|height| {
                    let inner = vec![node(around(Display::Block, px(30.)), vec![])];
                    node(around(Display::Block, height), inner)
                });
                let root = node(container.clone(), vec![node(grid.clone(), items.into())]);
                let mut tree = SimpleTree::default();
                let key = insert(&mut tree, None, &root);
                let hints = tree.hints(tree.children(key)[0]);
                let boxes = LAYOUTS.map(|layout| boxes(&layout(&root)));
                (hints.node_no_own_block_basis(), boxes)
            };
            for container in &containers {
                let (flag, with) = laid_out(container, &grid);
                let (kept, without) = laid_out(container, &keeps);
                assert_eq!([flag, kept], [ignores, false], "{name}");
                assert_eq!(with, without, "{name} in {:?}", container.display);
            }
        }
    }
}

/// A grid is held at its maximum height. A line of a wrapping column that then stretches it to
/// another width sizes its row again, down to the least height of the item, 40px, and an item
/// 60px high is centred over that. The numbers are Chromium's. In a new width they are also
/// Firefox's, which gives them at the same width too.
#[test]
fn a_grid_at_its_maximum_height_sizes_its_row_again_in_a_wider_line() {
    let grid = |width, align_self| {
        let mut held = style(Display::Grid);
        held.max_size[1] = px(20.);
        (held.align_items, held.align_self) = (AlignItems::Center, align_self);
        let mut item = style(Display::Block);
        item.min_size[1] = px(40.);
        let mut inside = style(Display::Block);
        inside.size = [px(width), px(60.)];
        node(held, vec![node(item, vec![node(inside, vec![])])])
    };
    let column = |flex_wrap, grid| {
        let mut column = style(Display::Flex);
        (column.flex_direction, column.flex_wrap) = (FlexDirection::Column, flex_wrap);
        node(column, vec![grid])
    };
    let boxes = |grid: f32, y: f32, inside: f32| {
        [
            [0., 0., 320., 20.],
            [0., 0., grid, 20.],
            [0., y, grid, 60.],
            [0., 0., inside, 60.],
        ]
    };
    let (stretched, start) = (AlignSelf::Auto, AlignSelf::FlexStart);
    for (wrap, width, align, expected) in [
        (FlexWrap::Wrap, 100., stretched, boxes(320., -10., 100.)),
        (FlexWrap::Wrap, 320., stretched, boxes(320., 0., 320.)),
        (FlexWrap::Wrap, 100., start, boxes(100., 0., 100.)),
        (FlexWrap::Nowrap, 100., stretched, boxes(320., 0., 100.)),
    ] {
        assert_boxes(column(wrap, grid(width, align)), &expected);
    }
}

/// The width that a grid takes from its content follows its height limits as it follows its
/// `height`: Chromium's boxes. Firefox lays it out the same with either, but as if the square in
/// it had no width.
#[test]
fn a_grid_is_as_wide_as_a_square_in_its_minimum_height() {
    fn minimum(s: &mut BoxStyle) {
        s.min_size[1] = px(250.);
    }
    fn rows(s: &mut BoxStyle, rows: Vec<GridTrackSize>) {
        minimum(s);
        s.grid.rows = rows;
    }
    const HALF: LengthValue = LengthValue::Percent(0.5);
    let (auto, given) = (LengthValue::Auto, px(400.));
    type Case = (&'static str, LengthValue, fn(&mut BoxStyle), [f32; 4]);
    let cases: [Case; 17] = [
        ("a height", auto, |s| s.size[1] = px(250.), [250.; 4]),
        ("a minimum", auto, minimum, [250.; 4]),
        ("a minimum in a given height", given, minimum, [250.; 4]),
        ("half of no height", auto, |s| s.min_size[1] = HALF, [0.; 4]),
        (
            "half of a height",
            given,
            |s| s.min_size[1] = HALF,
            [200.; 4],
        ),
        (
            "a minimum that grows",
            given,
            |s| {
                minimum(s);
                s.flex_grow = 1.;
            },
            [400.; 4],
        ),
        (
            "a maximum that stops growth",
            given,
            |s| {
                s.max_size[1] = px(250.);
                s.flex_grow = 1.;
            },
            [250.; 4],
        ),
        (
            "a minimum over a height",
            auto,
            |s| {
                minimum(s);
                s.size[1] = px(100.);
            },
            [250.; 4],
        ),
        (
            "a minimum over half of no height",
            auto,
            |s| {
                minimum(s);
                s.size[1] = HALF;
            },
            [250.; 4],
        ),
        (
            "a maximum under a height",
            auto,
            |s| {
                s.max_size[1] = px(250.);
                s.size[1] = px(300.);
            },
            [250.; 4],
        ),
        (
            "a minimum over a basis",
            auto,
            |s| {
                minimum(s);
                s.flex_basis = px(100.);
            },
            [250.; 4],
        ),
        ("a basis", auto, |s| s.flex_basis = px(250.), [250.; 4]),
        (
            "a min-content row",
            auto,
            |s| rows(s, vec![GridTrackSize::MinContent]),
            [0., 250., 0., 0.],
        ),
        (
            "two rows",
            auto,
            |s| rows(s, vec![GridTrackSize::Auto; 2]),
            [125., 250., 187.5, 187.5],
        ),
        (
            "a flexible row",
            auto,
            |s| rows(s, vec![GridTrackSize::Fr(1.)]),
            [0., 250., 0., 0.],
        ),
        (
            "rows at the start",
            auto,
            |s| {
                minimum(s);
                s.align_content = AlignContent::Start;
            },
            [0., 250., 0., 0.],
        ),
        (
            "padding",
            auto,
            |s| {
                minimum(s);
                s.padding = [px(10.); 4];
            },
            [270., 270., 250., 250.],
        ),
    ];
    for (name, height, edit, expected) in cases {
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.align_items = AlignItems::FlexStart;
        column.size = [px(320.), height];
        let mut grid = style(Display::Grid);
        edit(&mut grid);
        let mut square = style(Display::Block);
        square.aspect_ratio = Some(AspectRatio::new(1., 1.));
        let grid = node(grid, vec![node(square, vec![])]);
        let root = node(column, vec![grid]);
        let paths = [
            ("cold", solve(&root, u32::MAX)),
            ("general", solve(&root, 1)),
            ("turn", solve_in_turn(&root)),
        ];
        for (path, tree) in paths {
            let boxes = boxes(&tree);
            let sizes = [boxes[1][2], boxes[1][3], boxes[2][2], boxes[2][3]];
            assert_eq!(sizes, expected, "{name}, {path}");
        }
    }
}

/// A square that takes its height from its row lets a maximum height shrink the row of an item that
/// clips, as `height` does, also where it leaves its column as wide as before: Chromium's boxes.
/// Firefox shrinks the row in every column, and never in a block.
#[test]
fn a_maximum_height_shrinks_the_row_beside_a_square() {
    use AlignSelf::{Auto, Center, Normal, Start, Stretch};
    for (align, clipped) in [
        (Auto, 0.),
        (Normal, 0.),
        (Stretch, 0.),
        (Start, 10.),
        (Center, 10.),
    ] {
        for inside in [Display::Flex, Display::Block] {
            let mut page = style(inside);
            page.flex_direction = FlexDirection::Column;
            page.size[0] = px(101.);
            let mut grid = style(Display::Grid);
            grid.grid.columns = vec![GridTrackSize::Fr(1.)];
            grid.max_size[1] = px(19.);
            let mut clip = style(Display::Block);
            clip.overflow = [Overflow::Hidden; 2];
            let mut square = style(Display::Block);
            square.aspect_ratio = Some(AspectRatio::new(1., 1.));
            square.align_self = align;
            let sized = |width| {
                let mut s = style(Display::Block);
                s.size = [px(width), px(10.)];
                node(s, vec![])
            };
            let items = vec![
                node(clip, vec![sized(20.)]),
                node(square, vec![sized(150.)]),
            ];
            assert_boxes(
                node(page, vec![node(grid, items)]),
                &[
                    [0., 0., 101., 19.],
                    [0., 0., 101., 19.],
                    [0., 0., 150., clipped],
                    [0., 0., 20., 10.],
                    [0., clipped, 150., 150.],
                    [0., 0., 150., 10.],
                ],
            );
        }
    }
}

/// Flexible tracks that lose a part of a layout unit in the size of their content share that size
/// again as a given one, wherever the grid is. The boxes are Chromium's.
#[test]
fn a_grid_shares_its_content_size_again() {
    let grid = |axis: usize, edit: fn(&mut BoxStyle)| {
        let item = |line, size: f32| {
            let mut s = style(Display::Block);
            s.size = [px(10.); 2];
            s.size[axis] = px(size);
            s.grid_item.placement[axis] = [GridLine::Line(line), GridLine::Auto];
            node(s, vec![])
        };
        let mut s = style(Display::Grid);
        s.size[0] = [LengthValue::Keyword(SizeKeyword::MaxContent), px(20.)][axis];
        let tracks = [3., 1., 3.].map(GridTrackSize::Fr).into();
        if axis == 0 {
            s.grid.columns = tracks;
        } else {
            s.grid.rows = tracks;
        }
        edit(&mut s);
        node(s, vec![item(2, 1.), item(3, 154.)])
    };
    let starts = |root: &Node, axis: usize| {
        let layouts = [solve(root, u32::MAX), solve(root, 1), solve_in_turn(root)];
        layouts.map(|tree| {
            let all = boxes(&tree);
            [all.len() - 2, all.len() - 1].map(|item| all[item][axis])
        })
    };
    let shares = [153.984375, 205.328125];
    for axis in [0, 1] {
        let grid = grid(axis, |_| {});
        assert_eq!(starts(&grid, axis), [shares; 3]);
        // The columns shrink to the width of the row.
        let shares = [[124.5, 166.], shares][axis];
        let row = node(style(Display::Flex), vec![grid]);
        assert_eq!(starts(&row, axis), [shares; 3]);
    }
    let higher = grid(1, |s| s.min_size[1] = px(400.));
    assert_eq!(starts(&higher, 1), [[171.421875, 228.5625]; 3]);
    let lower = grid(1, |s| s.max_size[1] = px(300.));
    assert_eq!(starts(&lower, 1), [[109.5, 146.]; 3]);
}

/// A maximum height also shrinks the rows beside content that turns the height of its row into a
/// width: a column that wraps, or a square without a width of its own. The item takes that height
/// if it is stretched or its height is a percentage. Chromium's boxes. Firefox never shrinks the
/// rows in a block.
#[test]
fn a_maximum_height_shrinks_the_rows_beside_content_that_reads_its_row() {
    use AlignSelf::{Auto, Start};
    let block = |size| {
        let mut s = style(Display::Block);
        s.size = size;
        s
    };
    let auto = LengthValue::Auto;
    let half = LengthValue::Percent(0.5);
    let line = || node(block([px(20.), px(50.)]), vec![]);
    let lines = || vec![line(), line()];
    let square = |width, align| {
        let mut s = block([width, auto]);
        s.align_self = align;
        s.aspect_ratio = Some(AspectRatio::new(1., 1.));
        vec![node(s, vec![])]
    };
    let picture = |align| {
        let mut s = block([auto; 2]);
        s.align_self = align;
        vec![image(s)]
    };
    let below = [[0., 0., 20., 50.], [0., 50., 20., 50.]];
    let beside = [[0., 0., 20., 50.], [160., 0., 20., 50.]];
    // The first row, the second one, the height of the item in it and the boxes in the item.
    for (content, align, height, [first, second, item], inner) in [
        (lines(), Auto, auto, [20., 100., 100.], &below[..]),
        (lines(), Start, auto, [60., 100., 100.], &below),
        (lines(), Start, half, [20., 100., 50.], &beside),
        (square(auto, Auto), Auto, auto, [30., 0., 0.], &[[0.; 4]]),
        (square(auto, Auto), Start, auto, [60., 0., 0.], &[[0.; 4]]),
        (square(auto, Start), Auto, auto, [60., 0., 0.], &[[0.; 4]]),
        (
            square(half, Auto),
            Auto,
            auto,
            [20., 160., 160.],
            &[[0., 0., 160., 160.]],
        ),
        (
            picture(Auto),
            Auto,
            auto,
            [20., 20., 20.],
            &[[0., 0., 40., 20.]],
        ),
        (
            picture(Start),
            Auto,
            auto,
            [60., 20., 20.],
            &[[0., 0., 40., 20.]],
        ),
        (
            square(px(40.), Auto),
            Auto,
            auto,
            [60., 40., 40.],
            &[[0., 0., 40., 40.]],
        ),
    ] {
        let mut s = style(Display::Flex);
        (s.align_self, s.size[1]) = (align, height);
        if content.len() == 2 {
            (s.flex_direction, s.flex_wrap) = (FlexDirection::Column, FlexWrap::Wrap);
        }
        let mut grid = style(Display::Grid);
        grid.max_size[1] = px(100.);
        grid.grid.rows = vec![GridTrackSize::MinMax(Box::new((
            GridTrackSize::Length(px(20.)),
            GridTrackSize::Length(px(60.)),
        )))];
        let items = vec![
            node(block([auto, px(10.)]), vec![]),
            node(s, content),
            node(block([auto, px(70.)]), vec![]),
        ];
        let mut boxes = vec![
            [0., 0., 320., 100.],
            [0., 0., 320., 10.],
            [0., first, 320., item],
        ];
        boxes.extend(inner);
        boxes.push([0., first + second, 320., 70.]);
        assert_boxes(node(grid, items), &boxes);
    }
}

/// Two boxes below each other are 95px high in a grid of at most 80px. The rows shrink to 80px
/// only if the column that wraps takes its width from them.
#[test]
fn a_column_of_a_given_width_keeps_its_height_in_a_grid_at_its_maximum() {
    let [auto, half] = [LengthValue::Auto, LengthValue::Percent(0.5)];
    let [least, most] =
        [SizeKeyword::MinContent, SizeKeyword::MaxContent].map(LengthValue::Keyword);
    // The width of the column and its limits, its size, and where its second box stands.
    for (widths, size, second) in [
        ([px(60.), auto, auto], [60., 95.], [0., 50.]),
        ([half, auto, auto], [160., 80.], [80., 0.]),
        ([least, auto, auto], [20., 80.], [20., 0.]),
        ([px(60.), least, auto], [60., 80.], [30., 0.]),
        ([px(60.), auto, most], [40., 80.], [20., 0.]),
        ([auto, px(60.), auto], [320., 80.], [160., 0.]),
        ([auto; 3], [320., 80.], [160., 0.]),
    ] {
        let mut s = style(Display::Flex);
        s.flex_direction = FlexDirection::Column;
        s.flex_wrap = FlexWrap::Wrap;
        [s.size[0], s.min_size[0], s.max_size[0]] = widths;
        s.min_size[1] = px(60.);
        let inside = [50., 45.].map(|height| {
            let mut s = style(Display::Block);
            s.size = [px(20.), px(height)];
            node(s, vec![])
        });
        let mut grid = style(Display::Grid);
        grid.max_size[1] = px(80.);
        let root = node(grid, vec![node(s, inside.into())]);
        assert_boxes(
            root,
            &[
                [0., 0., 320., 80.],
                [0., 0., size[0], size[1]],
                [0., 0., 20., 50.],
                [second[0], second[1], 20., 45.],
            ],
        );
    }
}

/// Whether a percentage height of a grid decides how wide the image in it makes the item, which is
/// the grid or a box around it and another. A `min-height` alone does so only in a row that is
/// known before its items are sized. The boxes are Chromium's.
#[test]
fn a_percentage_minimum_height_widens_a_grid_only_in_a_known_row() {
    let (auto, half, full) = (
        LengthValue::Auto,
        LengthValue::Percent(0.5),
        LengthValue::Percent(1.),
    );
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    for known_row in [false, true] {
        let mut grid = style(Display::Grid);
        grid.justify_content = JustifyContent::FlexStart;
        if known_row {
            grid.grid.rows = vec![GridTrackSize::Length(px(100.))];
        } else {
            grid.size[1] = px(100.);
        }
        for (height, minimum) in [(auto, full), (full, auto), (half, full)] {
            let first = height == auto && !known_row;
            let width = if first { 40. } else { 200. };
            let mut picture = style(Display::Block);
            picture.size[1] = full;
            let mut inner = style(Display::Grid);
            inner.align_self = AlignSelf::Start;
            inner.size[1] = height;
            inner.min_size[1] = minimum;
            let boxes = [[0., 0., width, 100.], [0., 0., 200., 100.]];
            let outer = [[0., 0., 320., 100.], [0., 0., width, 100.]];
            let item = node(inner.clone(), vec![image(picture.clone())]);
            assert_boxes(
                node(grid.clone(), vec![item]),
                &[&outer[..1], &boxes].concat(),
            );
            inner.align_self = AlignSelf::Auto;
            for around in [style(Display::Block), column.clone()] {
                let mut beside = style(Display::Block);
                beside.size[0] = px(30.);
                let item = node(inner.clone(), vec![image(picture.clone())]);
                let item = node(around, vec![node(beside, vec![]), item]);
                assert_boxes(
                    node(grid.clone(), vec![item]),
                    &[&outer[..], &[[0., 0., 30., 0.]], &boxes].concat(),
                );
            }
        }
    }
}

/// In a box whose height is a length, a percentage `min-height` of a grid counts in a row that is
/// not known before its items are sized. In a grid with a maximum height it does not widen the
/// item, but lets that height shrink the row of an item with a percentage height. The boxes are
/// Chromium's.
#[test]
fn a_percentage_minimum_height_counts_in_a_given_height_and_shrinks_the_rows_of_a_limited_grid() {
    let full = LengthValue::Percent(1.);
    let inside = || {
        let mut picture = style(Display::Block);
        picture.size[1] = full;
        let mut inner = style(Display::Grid);
        inner.min_size[1] = full;
        node(inner, vec![image(picture)])
    };
    let mut grid = style(Display::Grid);
    grid.justify_content = JustifyContent::FlexStart;
    let mut tall = grid.clone();
    tall.size[1] = px(100.);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    for mut around in [style(Display::Block), column] {
        around.size[1] = px(80.);
        let boxes = [[0., 0., 160., 80.]; 3];
        assert_boxes(
            node(tall.clone(), vec![node(around, vec![inside()])]),
            &[&[[0., 0., 320., 100.]], &boxes[..]].concat(),
        );
    }
    grid.max_size[1] = px(60.);
    let mut low = style(Display::Block);
    low.min_size[1] = px(30.);
    let mut limited = style(Display::Grid);
    limited.align_items = AlignItems::FlexStart;
    limited.min_size[1] = full;
    // The item, its height, the width of the image, and where the next row begins.
    let items = [(low, 30., 60., 30.), (limited, 0., 40., 0.)];
    for (around, height, width, next) in items {
        let mut beside = style(Display::Block);
        beside.size = [px(10.), px(100.)];
        let children = vec![node(around, vec![inside()]), node(beside, vec![])];
        let inner = f32::max(height, 20.);
        assert_boxes(
            node(grid.clone(), children),
            &[
                [0., 0., 320., 60.],
                [0., 0., 40., height],
                [0., 0., 40., inner],
                [0., 0., width, inner],
                [0., next, 10., 100.],
            ],
        );
    }
}

/// A flex container that a row stretches asks for the widths of its items only then. A grid in one
/// keeps the width that it had without its percentage `min-height`, unless the height was known
/// before. The boxes are Chromium's.
#[test]
fn a_grid_in_a_flex_container_in_a_late_row_keeps_its_first_width() {
    let full = LengthValue::Percent(1.);
    let mut wrapping = style(Display::Flex);
    wrapping.flex_wrap = FlexWrap::Wrap;
    let mut start = style(Display::Flex);
    start.align_items = AlignItems::FlexStart;
    let mut tall = style(Display::Flex);
    tall.size[1] = px(100.);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let (row, block) = (style(Display::Flex), style(Display::Block));
    for known_row in [false, true] {
        let mut grid = style(Display::Grid);
        grid.justify_content = JustifyContent::FlexStart;
        if known_row {
            grid.grid.rows = vec![GridTrackSize::Length(px(100.))];
        } else {
            grid.size[1] = px(100.);
        }
        for (around, known) in [
            (vec![&wrapping], false),
            (vec![&start], false),
            (vec![&row, &block], false),
            (vec![&row, &column], false),
            (vec![&tall, &block], true),
        ] {
            let mut picture = style(Display::Block);
            picture.size[1] = full;
            let mut inner = style(Display::Grid);
            inner.min_size[1] = full;
            let mut item = node(inner, vec![image(picture)]);
            let width = if known_row || known { 200. } else { 40. };
            let mut boxes = vec![[0., 0., 320., 100.]];
            for s in around.into_iter().rev() {
                item = node(s.clone(), vec![item]);
                boxes.push([0., 0., width, 100.]);
            }
            boxes.extend([[0., 0., width, 100.], [0., 0., 200., 100.]]);
            assert_boxes(node(grid.clone(), vec![item]), &boxes);
        }
    }
}

/// An item that is as wide as its content keeps the width that it had before its row had a height,
/// whether its alignment or a keyword fits it. The boxes are Chromium's.
#[test]
fn an_item_that_fits_its_content_keeps_its_first_width_in_a_late_row() {
    let full = LengthValue::Percent(1.);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let mut aligned = style(Display::Block);
    aligned.grid_item.justify_self = GridAlignment::Standard(AlignSelf::Start);
    let mut fitted = column.clone();
    fitted.size[0] = LengthValue::Keyword(SizeKeyword::MinContent);
    column.grid_item = aligned.grid_item.clone();
    for item in [aligned, column, fitted] {
        let mut picture = style(Display::Block);
        picture.size[1] = full;
        let mut inner = style(Display::Grid);
        inner.min_size[1] = full;
        let mut grid = style(Display::Grid);
        grid.size[1] = px(100.);
        let item = node(item, vec![node(inner, vec![image(picture)])]);
        assert_boxes(
            node(grid, vec![item]),
            &[
                [0., 0., 320., 100.],
                [0., 0., 40., 100.],
                [0., 0., 40., 100.],
                [0., 0., 200., 100.],
            ],
        );
    }
}

/// A column that wraps gives its row's height to its items when it is laid out, but is as wide as
/// it was before the row had one, with one item or with two. The boxes are Chromium's.
#[test]
fn a_column_that_wraps_keeps_its_first_width_in_a_late_row() {
    let full = LengthValue::Percent(1.);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    column.flex_wrap = FlexWrap::Wrap;
    let mut grid = style(Display::Grid);
    grid.size[1] = px(100.);
    grid.justify_content = JustifyContent::FlexStart;
    for before in [false, true] {
        let mut picture = style(Display::Block);
        picture.size[1] = full;
        let mut inner = style(Display::Grid);
        inner.min_size[1] = full;
        let mut items = vec![node(inner, vec![image(picture)])];
        let mut boxes = vec![[0., 0., 320., 100.], [0., 0., 40., 100.]];
        if before {
            let mut low = style(Display::Block);
            low.size[1] = px(20.);
            items.insert(0, node(low, vec![]));
            boxes.push([0., 0., 0., 20.]);
        }
        boxes.extend([[0., 0., 200., 100.]; 2]);
        let page = node(grid.clone(), vec![node(column.clone(), items)]);
        assert_boxes(page, &boxes);
    }
}

/// Its lines are as wide as before too: a grid in an item leaves out its percentage `min-height`
/// in both. The boxes are Chromium's.
#[test]
fn the_items_of_a_column_that_wraps_keep_their_first_width_in_a_late_row() {
    let full = LengthValue::Percent(1.);
    for given in [LengthValue::Auto, px(100.)] {
        let height = if given.is_auto() { 40. } else { 100. };
        let mut grid = style(Display::Grid);
        grid.size[1] = given;
        grid.justify_content = JustifyContent::FlexStart;
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.flex_wrap = FlexWrap::Wrap;
        let mut inner = style(Display::Grid);
        inner.min_size[1] = full;
        let mut picture = style(Display::Block);
        picture.size[1] = full;
        let mut low = style(Display::Block);
        low.size[1] = px(20.);
        let item = node(
            style(Display::Block),
            vec![node(inner, vec![image(picture)]), node(low, vec![])],
        );
        assert_boxes(
            node(grid, vec![node(column, vec![item])]),
            &[
                [0., 0., 320., height],
                [0., 0., 40., height],
                [0., 0., 40., 40.],
                [0., 0., 40., 40.],
                [0., 0., 80., 40.],
                [0., 40., 40., 20.],
            ],
        );
    }
}
