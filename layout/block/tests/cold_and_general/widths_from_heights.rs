//! Boxes whose width follows a height: by a ratio, or as an image. In every container, first
//! layouts and edits must size them as a fresh general layout does.
use super::*;

type Change = (&'static str, fn(&mut BoxStyle));

const CHANGES: [Change; 15] = [
    ("none", |_| {}),
    ("width 50%", |s| s.size[0] = LengthValue::Percent(0.5)),
    ("width 200px", |s| s.size[0] = px(200.)),
    ("width min-content", |s| {
        s.size[0] = LengthValue::Keyword(SizeKeyword::MinContent)
    }),
    ("height 50%", |s| s.size[1] = LengthValue::Percent(0.5)),
    ("height 30px", |s| s.size[1] = px(30.)),
    ("min-width 0", |s| s.min_size[0] = px(0.)),
    ("max-width 50%", |s| {
        s.max_size[0] = LengthValue::Percent(0.5)
    }),
    ("min-height 100%", |s| {
        s.min_size[1] = LengthValue::Percent(1.)
    }),
    ("min-height 120px", |s| s.min_size[1] = px(120.)),
    ("max-height 50%", |s| {
        s.max_size[1] = LengthValue::Percent(0.5)
    }),
    ("flex-basis 0", |s| s.flex_basis = px(0.)),
    ("flex-grow 1", |s| s.flex_grow = 1.),
    ("flex-shrink 0", |s| s.flex_shrink = 0.),
    ("align-self start", |s| s.align_self = AlignSelf::Start),
];

const CONTAINERS: [&str; 11] = [
    "block",
    "absolute",
    "row",
    "column",
    "wrapping row",
    "flexible grid",
    "automatic grid",
    "grid with a row",
    "flexible lanes",
    "automatic lanes",
    "table",
];

fn container(name: &str) -> BoxStyle {
    let mut s = style(match name {
        "block" | "absolute" => Display::Block,
        "row" | "column" | "wrapping row" => Display::Flex,
        "flexible lanes" | "automatic lanes" => Display::GridLanes,
        "table" => Display::Table,
        _ => Display::Grid,
    });
    match name {
        "absolute" => s.position = Position::Absolute,
        "column" => {
            s.flex_direction = FlexDirection::Column;
            s.align_items = AlignItems::FlexStart;
        }
        "wrapping row" => s.flex_wrap = FlexWrap::Wrap,
        "flexible grid" | "flexible lanes" => s.grid.columns = vec![GridTrackSize::Fr(1.); 2],
        "table" => s.grid.columns = vec![GridTrackSize::Auto; 2],
        "automatic grid" | "grid with a row" | "automatic lanes" => {
            s.grid.columns = vec![GridTrackSize::Auto; 2];
            s.justify_content = JustifyContent::Start;
        }
        _ => {}
    }
    if name == "grid with a row" {
        s.grid.rows = vec![GridTrackSize::Length(px(60.))];
    }
    s
}

/// An image with natural dimensions and no `aspect-ratio`.
fn plain_image(s: BoxStyle) -> Node {
    let mut image = image(s);
    image.0.aspect_ratio = None;
    image
}

fn boxed(is_image: bool, change: Change) -> Node {
    let mut s = style(Display::Block);
    change.1(&mut s);
    if is_image {
        return plain_image(s);
    }
    s.aspect_ratio = Some(AspectRatio::new(3., 1.));
    node(s, vec![])
}

#[test]
fn a_width_that_follows_a_height_is_the_same_on_every_path() {
    for name in CONTAINERS {
        for (direction, height) in [
            (None, LengthValue::Auto),
            (Some(FlexDirection::Row), px(87.)),
            (Some(FlexDirection::Row), LengthValue::Percent(1.)),
            (Some(FlexDirection::Column), px(87.)),
        ] {
            for is_image in [false, true] {
                let tree = |change| {
                    let mut item = boxed(is_image, change);
                    if let Some(direction) = direction {
                        let mut s = style(Display::Flex);
                        s.flex_direction = direction;
                        s.size[1] = height;
                        item = node(s, vec![item]);
                    }
                    let first = node(style(Display::Block), vec![]);
                    let mut s = container(name);
                    s.size[1] = px(120.);
                    node(style(Display::Block), vec![node(s, vec![first, item])])
                };
                let path: &[usize] = if direction.is_some() {
                    &[0, 1, 0]
                } else {
                    &[0, 1]
                };
                for change in CHANGES {
                    // The last line that a failure prints names its tree.
                    println!(
                        "{name}, {direction:?} {height:?}, image {is_image}, {}",
                        change.0
                    );
                    let boxes = |budget| {
                        let answer = solve(&tree(change), budget);
                        answer.fragments.iter().map(placed).collect::<Vec<_>>()
                    };
                    assert_eq!(boxes(u32::MAX), boxes(1));
                    assert_edit(tree(CHANGES[0]), path, boxed(is_image, change).0);
                    assert_edit(tree(change), path, boxed(is_image, CHANGES[0]).0);
                }
            }
        }
    }
}

/// The least width that a percentage gives an image (CSS Sizing 3 §5.2.2) is not the size that
/// `min-content` names. The boxes are Chromium's and Firefox's.
#[test]
fn an_image_of_min_content_width_and_a_percentage_maximum_keeps_its_column_wide() {
    let mut s = style(Display::Block);
    s.size[0] = LengthValue::Keyword(SizeKeyword::MinContent);
    s.max_size[0] = LengthValue::Percent(0.5);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let mut row = style(Display::Flex);
    row.size[1] = px(87.);
    assert_boxes(
        node(row, vec![node(column, vec![plain_image(s)])]),
        &[[0., 0., 320., 87.], [0., 0., 40., 87.], [0., 0., 20., 10.]],
    );
}

/// The height that stretches an image raises its automatic minimum width up to its own width
/// (CSS Flexbox 1 §4.5). The boxes are Chromium's and Firefox's.
#[test]
fn a_stretched_image_with_a_flex_basis_widens_its_grid_column() {
    let mut s = style(Display::Block);
    s.size[0] = px(200.);
    s.flex_basis = px(0.);
    let mut grid = container("flexible grid");
    grid.size[1] = px(120.);
    let first = node(style(Display::Block), vec![]);
    let row = node(style(Display::Flex), vec![plain_image(s)]);
    assert_boxes(
        node(grid, vec![first, row]),
        &[
            [0., 0., 320., 120.],
            [0., 0., 120., 120.],
            [120., 0., 200., 120.],
            [0., 0., 200., 120.],
        ],
    );
}

/// An item of a column is definite once the column has given it its height (CSS Flexbox 1 §9.8).
/// Percentages carry that to a row in it, and the image there follows it past its own width where
/// a keyword minimum asks for that. Its ratio is in its source or in its style. Chromium's boxes.
#[test]
fn an_image_with_a_keyword_minimum_follows_a_height_that_percentages_carry() {
    use SizeKeyword::{MaxContent, MinContent};
    let least = |word| LengthValue::Keyword(word);
    for (minimum, used) in [
        (least(MaxContent), 120.),
        (least(MinContent), 120.),
        (LengthValue::Auto, 56.),
        (px(0.), 56.),
    ] {
        for ratio in [None, Some(AspectRatio::new(2., 1.))] {
            let mut picture = image(style(Display::Block));
            (picture.0.size[0], picture.0.min_size[0]) = (px(56.), minimum.clone());
            picture.0.aspect_ratio = ratio;
            let mut row = style(Display::Flex);
            row.size[1] = LengthValue::Percent(1.);
            let mut inside = style(Display::Block);
            (inside.size[1], inside.min_size[1]) = (LengthValue::Percent(1.), px(60.));
            let inside = node(inside, vec![node(row, vec![picture])]);
            let mut column = style(Display::Flex);
            column.flex_direction = FlexDirection::Column;
            column.align_items = AlignItems::Center;
            column.size = [px(400.), px(14.)];
            let tree = node(column, vec![node(style(Display::Block), vec![inside])]);
            let held = [0., 0., used, 60.];
            let item = [(400. - used) / 2., 0., used, 60.];
            assert_boxes(tree, &[[0., 0., 400., 14.], item, held, held, held]);
        }
    }
}

/// A row in a column as wide as its content, whose height is given: the row's height is then
/// definite too (CSS Flexbox 1 §9.8), a percentage of it gives a box its height, and the box's
/// ratio of 3 widens the row. The boxes are Chromium's and Firefox's.
#[test]
fn a_percentage_height_with_a_ratio_widens_its_row() {
    type Set = fn(&mut BoxStyle, &mut BoxStyle, &mut BoxStyle);
    // The column's width, the row's x, width and height, and the size of the box in it.
    let forms: [(&str, Set, [f32; 6]); 9] = [
        ("center", |_, _, _| {}, [0., -18., 36., 12., 36., 12.]),
        (
            "flex-end",
            |column, _, _| column.align_items = AlignItems::FlexEnd,
            [0., -36., 36., 12., 36., 12.],
        ),
        (
            "flex-start",
            |column, _, _| column.align_items = AlignItems::FlexStart,
            [0., 0., 36., 12., 36., 12.],
        ),
        (
            "align-self: center",
            |column, row, _| {
                column.align_items = AlignItems::Stretch;
                row.align_self = AlignSelf::Center;
            },
            [0., -18., 36., 12., 36., 12.],
        ),
        (
            "margin: 0 auto",
            |column, row, _| {
                column.align_items = AlignItems::Stretch;
                [row.margin[1], row.margin[3]] = [LengthValue::Auto; 2];
            },
            [0., 0., 36., 12., 36., 12.],
        ),
        (
            "height: 50%",
            |_, _, item| item.size[1] = LengthValue::Percent(0.5),
            [0., -9., 18., 12., 18., 6.],
        ),
        (
            "height: 40px; max-height: 50%",
            |_, _, item| {
                item.size[1] = px(40.);
                item.max_size[1] = LengthValue::Percent(0.5);
            },
            [120., 30., 60., 40., 60., 20.],
        ),
        (
            "flex-grow: 1",
            |_, row, _| row.flex_grow = 1.,
            [0., -90., 180., 60., 180., 60.],
        ),
        (
            "flex-shrink: 0",
            |_, _, item| item.flex_shrink = 0.,
            [0., -18., 36., 12., 36., 12.],
        ),
    ];
    for (name, set, [column_w, x, w, h, item_w, item_h]) in forms {
        println!("{name}");
        let mut column = style(Display::Flex);
        (column.flex_direction, column.align_items) = (FlexDirection::Column, AlignItems::Center);
        column.size[1] = px(60.);
        let mut row = style(Display::Flex);
        let mut item = style(Display::Block);
        item.size[1] = LengthValue::Percent(1.);
        item.aspect_ratio = Some(AspectRatio::new(3., 1.));
        set(&mut column, &mut row, &mut item);
        let mut strut = style(Display::Block);
        strut.size[1] = px(12.);
        let row = node(row, vec![node(strut, vec![]), node(item, vec![])]);
        assert_boxes(
            node(style(Display::Flex), vec![node(column, vec![row])]),
            &[
                [0., 0., 320., 60.],
                [0., 0., column_w, 60.],
                [x, 0., w, h],
                [0., 0., 0., 12.],
                [0., 0., item_w, item_h],
            ],
        );
    }
}

/// The browsers' boxes. A column makes a grid higher than its content. The rows are stretched to
/// that height only after the columns are sized by rows in the grid's own limits.
#[test]
fn a_column_makes_a_grid_higher_after_its_columns_are_sized() {
    let ratio = |ratio, edit: fn(&mut BoxStyle)| {
        let mut s = style(Display::Block);
        s.aspect_ratio = Some(AspectRatio::new(ratio, 1.));
        edit(&mut s);
        node(s, vec![])
    };
    let half = || ratio(1., |s| s.size[0] = LengthValue::Percent(0.5));
    let full = || ratio(3., |s| s.min_size[1] = LengthValue::Percent(1.));
    let row = node(style(Display::Flex), vec![half()]);
    let holder = || node(style(Display::Block), vec![full()]);
    let square = || ratio(1., |_| ());
    let auto = || vec![GridTrackSize::Auto];
    for (width, height, least, rows, item, sizes) in [
        (201., 250., 0., vec![], square(), vec![[201., 201.]]),
        (201., 250., 100., auto(), square(), vec![[201., 201.]]),
        (
            201.,
            250.,
            0.,
            vec![],
            row,
            vec![[201., 250.], [100.5, 250.]],
        ),
        (
            34.,
            120.,
            0.,
            vec![],
            holder(),
            vec![[34., 120.], [360., 120.]],
        ),
        // Firefox makes the item 34px wide.
        (
            34.,
            120.,
            100.,
            auto(),
            holder(),
            vec![[300., 120.], [360., 120.]],
        ),
    ] {
        let mut grid = style(Display::Grid);
        (grid.flex_grow, grid.min_size[1], grid.grid.rows) = (1., px(least), rows.into());
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.min_size[1] = px(height);
        let mut page = style(Display::Block);
        page.size[0] = px(width);
        let page = node(page, vec![node(column, vec![node(grid, vec![item])])]);
        let around = [[0., 0., width, height]; 3].into_iter();
        let inside = sizes.into_iter().map(|[w, h]| [0., 0., w, h]);
        assert_boxes(page, &around.chain(inside).collect::<Vec<_>>());
    }
}

/// Chromium's boxes. A column stretches no row of a grid as high as its content cut at its maximum,
/// so the rows keep the sizes that the columns were sized by.
#[test]
fn a_column_keeps_the_rows_of_a_grid_at_its_maximum_height() {
    let sized = |edit: &dyn Fn(&mut BoxStyle)| {
        let mut s = style(Display::Block);
        edit(&mut s);
        node(s, vec![])
    };
    let tall = sized(&|s| s.aspect_ratio = Some(AspectRatio::new(1., 2.)));
    let square = sized(&|s| {
        s.aspect_ratio = Some(AspectRatio::new(1., 1.));
        s.size[1] = LengthValue::Percent(0.5);
    });
    let mark = sized(&|s| s.size = [px(20.), px(10.)]);
    let mut centered = style(Display::Block);
    centered.align_self = AlignSelf::Center;
    let mut grid = style(Display::Grid);
    grid.max_size[1] = px(40.);
    grid.grid.rows = vec![GridTrackSize::MinMax(Box::new((
        GridTrackSize::Length(px(20.)),
        GridTrackSize::Length(px(60.)),
    )))];
    let items = vec![
        node(style(Display::Flex), vec![tall]),
        node(style(Display::Block), vec![square]),
        node(centered, vec![mark]),
    ];
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let column = node(column, vec![node(grid, items)]);
    let row = node(
        style(Display::Flex),
        vec![node(style(Display::Block), vec![column])],
    );
    let boxes = [
        [0., 0., 320., 40.],
        [0., 0., 320., 40.],
        [0., 0., 30., 40.],
        [0., 0., 30., 40.],
        [0., 0., 30., 40.],
        [0., 0., 30., 20.],
        [0., 0., 10., 20.],
        [0., 20., 30., 30.],
        [0., 0., 15., 15.],
        [0., 50., 30., 10.],
        [0., 0., 20., 10.],
    ];
    assert_boxes(node(style(Display::Block), vec![row]), &boxes);
}

/// Chromium's boxes. A column can also make a grid as high as its own maximum. The columns are then
/// sized first as well, but not if the grid's own limits leave it only that height.
#[test]
fn a_column_makes_a_grid_as_high_as_its_maximum_after_its_columns_are_sized() {
    for (least, item) in [(0., [17., 60.]), (60., [60., 60.])] {
        let mut square = style(Display::Block);
        square.aspect_ratio = Some(AspectRatio::new(1., 1.));
        let row = node(style(Display::Flex), vec![node(square, vec![])]);
        let mut grid = style(Display::Grid);
        (grid.flex_grow, grid.min_size[1], grid.max_size[1]) = (1., px(least), px(60.));
        grid.grid.columns = vec![GridTrackSize::Auto; 2];
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.min_size[1] = px(250.);
        let mut page = style(Display::Block);
        page.size[0] = px(34.);
        let page = node(page, vec![node(column, vec![node(grid, vec![row])])]);
        let [w, h] = item;
        let boxes = [
            [0., 0., 34., 250.],
            [0., 0., 34., 250.],
            [0., 0., 34., 60.],
            [0., 0., w, h],
            [0., 0., 60., 60.],
        ];
        assert_boxes(page, &boxes);
    }
}

/// Chromium's boxes. A wrapping column in a grid of `auto` columns is one or two lines wide by the
/// height of its row, and a `1fr` row is higher than its content only by the grid's minimum height.
/// An automatic height gives the row that minimum after the columns are sized a second time. In a
/// column of 150px the grid's height is definite (CSS Flexbox 1 §9.8), and the row has it before.
#[test]
fn a_grids_columns_follow_the_height_a_column_gives_it() {
    for (height, width) in [(LengthValue::Auto, 190.), (px(150.), 180.)] {
        let mut half = style(Display::Block);
        half.min_size[1] = LengthValue::Percent(0.5);
        let mut wrapping = style(Display::Flex);
        wrapping.flex_direction = FlexDirection::Column;
        wrapping.flex_wrap = FlexWrap::Wrap;
        let bar = |width, height| {
            let mut bar = style(Display::Block);
            bar.size = [px(width), height];
            node(bar, vec![])
        };
        let half = node(half, vec![bar(20., LengthValue::Auto)]);
        let wrapping = node(wrapping, vec![bar(40., px(16.)), half]);
        let mut grid = style(Display::Grid);
        grid.min_size[1] = px(100.);
        grid.grid.columns = vec![GridTrackSize::Auto; 2];
        grid.grid.rows = vec![GridTrackSize::Fr(1.)];
        let mut column = style(Display::Flex);
        column.flex_direction = FlexDirection::Column;
        column.size[1] = height;
        let page = node(column, vec![node(grid, vec![wrapping])]);
        let page_height = if height.is_auto() { 100. } else { 150. };
        let boxes = [
            [0., 0., 320., page_height],
            [0., 0., 320., 100.],
            [0., 0., width, 100.],
            [0., 0., 40., 16.],
            [0., 16., width, 50.],
            [0., 0., 20., 0.],
        ];
        assert_boxes(page, &boxes);
    }
}
