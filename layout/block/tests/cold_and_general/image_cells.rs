//! Images of a given width in the cells of a grid, and images that have not loaded. The boxes are those of Chromium and Firefox.
use super::implicit_column::{assert_cold_with_blocks, assert_cold_with_flex};
use super::unread_ratios::host_image;
use super::*;

/// In a container of the width, a grid as wide as its content: a column for the image, 40 by 20 by
/// nature, and one for a box of 10 by 50, which makes their row higher than the image.
fn beside_a_box(width: f32, image: &BoxStyle) -> Node {
    let mut grid = style(Display::Grid);
    grid.grid.columns = vec![GridTrackSize::Auto, GridTrackSize::Length(px(10.))];
    let mut beside = style(Display::Block);
    beside.size = [px(10.), px(50.)];
    let grid = node(grid, vec![host_image(image.clone()), node(beside, vec![])]);
    let mut around = style(Display::Flex);
    around.size[0] = px(width);
    node(around, vec![grid])
}

#[track_caller]
fn assert_cells(change: fn(&mut BoxStyle), is_cold: bool, in_100_and_30: [[f32; 5]; 2]) {
    let mut image = style(Display::Block);
    change(&mut image);
    for (width, [column, x, y, w, h]) in [100., 30.].into_iter().zip(in_100_and_30) {
        let root = beside_a_box(width, &image);
        assert_boxes(
            beside_a_box(width, &image),
            &[
                [0., 0., width, 50.],
                [0., 0., column + 10., 50.],
                [x, y, w, h],
                [column, 0., 10., 50.],
            ],
        );
        if is_cold {
            assert_cold_with_flex(&root);
        }
    }
}

/// An image of a percentage asks for its natural width, or for the one that its height gives, and
/// shrinks to its least width (CSS Sizing 3 §5.2.2).
#[test]
fn a_column_is_as_wide_as_an_image_of_a_given_width() {
    const ALL: LengthValue = LengthValue::Percent(1.);
    const HALF: LengthValue = LengthValue::Percent(0.5);
    for (change, boxes) in [
        (
            (|s| s.size[0] = ALL) as fn(&mut BoxStyle),
            [[40., 0., 0., 40., 20.], [20., 0., 0., 20., 10.]],
        ),
        (
            |s| s.size[0] = HALF,
            [[40., 0., 0., 20., 10.], [20., 0., 0., 10., 5.]],
        ),
        (
            |s| s.size = [ALL, px(30.)],
            [[60., 0., 0., 60., 30.], [20., 0., 0., 20., 30.]],
        ),
        (
            |s| (s.size[0], s.max_size[0]) = (ALL, px(30.)),
            [[30., 0., 0., 30., 15.], [20., 0., 0., 20., 10.]],
        ),
        (
            |s| (s.size[0], s.min_size[0]) = (ALL, px(50.)),
            [[50., 0., 0., 50., 25.]; 2],
        ),
        (|s| s.size[0] = px(80.), [[80., 0., 0., 80., 40.]; 2]),
        (
            |s| (s.size[0], s.max_size[0]) = (px(80.), HALF),
            [[80., 0., 0., 40., 20.], [20., 0., 0., 10., 5.]],
        ),
        (
            |s| {
                (s.size[0], s.max_size[0]) = (px(80.), ALL);
                s.min_size[0] = px(28.);
            },
            [[80., 0., 0., 80., 40.], [28., 0., 0., 28., 14.]],
        ),
        (
            |s| {
                (s.size[0], s.box_sizing) = (ALL, BoxSizing::BorderBox);
                (s.padding[1], s.padding[3]) = (px(4.), px(6.));
            },
            [[50., 0., 0., 50., 20.], [20., 0., 0., 20., 5.]],
        ),
        (
            |s| {
                s.size[0] = ALL;
                s.margin = [px(3.), px(5.), px(0.), px(2.)];
            },
            [[47., 2., 3., 47., 23.5], [20., 2., 3., 20., 10.]],
        ),
    ] {
        assert_cells(change, true, boxes);
    }
}

/// So the min-content size of a column is the least width of such an image.
#[test]
fn a_column_keeps_no_more_than_the_least_width_of_an_image_that_can_shrink() {
    let (half, auto) = (LengthValue::Percent(0.5), LengthValue::Auto);
    for ([size, least, most], column, [width, height]) in [
        ([half, auto, auto], 20., [10., 5.]),
        ([half, px(28.), auto], 28., [28., 14.]),
        ([px(80.), auto, half], 20., [10., 5.]),
        ([px(80.), auto, auto], 80., [80., 40.]),
    ] {
        let mut image = style(Display::Block);
        (image.size[0], image.min_size[0], image.max_size[0]) = (size, least, most);
        let mut root = beside_a_box(30., &image);
        root.2[0].0.grid.columns[0] =
            GridTrackSize::MinMax(Box::new((GridTrackSize::MinContent, GridTrackSize::Auto)));
        assert_cold_with_flex(&root);
        let grid = f32::max(column + 10., 30.);
        assert_boxes(
            root,
            &[
                [0., 0., 30., 50.],
                [0., 0., grid, 50.],
                [0., 0., width, height],
                [column, 0., 10., 50.],
            ],
        );
    }
}

/// In a row that is higher, an image keeps its height unless it says `stretch`.
#[test]
fn an_image_keeps_its_height_in_a_higher_row() {
    assert_cells(
        |s| (s.size[0], s.align_self) = (LengthValue::Percent(1.), AlignSelf::FlexEnd),
        true,
        [[40., 0., 30., 40., 20.], [20., 0., 40., 20., 10.]],
    );
    assert_cells(
        |s| (s.size, s.align_self) = ([px(80.), px(30.)], AlignSelf::Stretch),
        true,
        [[80., 0., 0., 80., 30.]; 2],
    );
    // Its height and its ratio give the column its width; Firefox leaves it at 40.
    let stretched = |s: &mut BoxStyle| {
        (s.size[0], s.align_self) = (LengthValue::Percent(1.), AlignSelf::Stretch);
    };
    assert_cells(
        stretched,
        false,
        [[90., 0., 0., 90., 50.], [20., 0., 0., 20., 50.]],
    );
    let mut image = style(Display::Block);
    stretched(&mut image);
    let mut root = beside_a_box(200., &image);
    root.0.display = Display::Block;
    root.2[0].0.justify_content = JustifyContent::Start;
    assert_boxes(
        root,
        &[
            [0., 0., 200., 50.],
            [0., 0., 200., 50.],
            [0., 0., 100., 50.],
            [100., 0., 10., 50.],
        ],
    );
}

/// A limit to the height limits the natural width of an image too, by the ratio.
#[test]
fn a_column_is_as_wide_as_an_image_of_a_limited_height() {
    assert_cells(
        |s| (s.size[0], s.max_size[1]) = (LengthValue::Percent(1.), px(15.)),
        false,
        [[30., 0., 0., 30., 15.], [20., 0., 0., 20., 10.]],
    );
    assert_cells(
        |s| (s.size[0], s.max_size[1]) = (px(80.), px(15.)),
        true,
        [[80., 0., 0., 80., 15.]; 2],
    );
}

/// The ratio in the style of an image, not the natural one, gives it a width from its height.
#[test]
fn a_column_is_as_wide_as_the_ratio_of_a_style_makes_an_image() {
    let image = BoxStyle {
        size: [LengthValue::Percent(1.), px(30.)],
        ..style(Display::Block)
    };
    let mut root = beside_a_box(100., &image);
    let image = &mut root.2[0].2[0].0;
    image.aspect_ratio = Some(AspectRatio::new(1., 1.));
    image.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: false,
    };
    assert_boxes(
        root,
        &[
            [0., 0., 100., 50.],
            [0., 0., 40., 50.],
            [0., 0., 30., 30.],
            [30., 0., 10., 50.],
        ],
    );
}

/// In a box of 100px in width before one of 10 by 50. Neither size of an image that has not loaded
/// gives the other, and one that the style does not give is zero. The boxes are the same in all of
/// its containers but for what stretches there.
#[test]
fn an_image_that_has_not_loaded_has_the_sizes_of_its_style() {
    const ALL: LengthValue = LengthValue::Percent(1.);
    let [column, mut cells] = [Display::Flex, Display::Grid].map(style);
    let column = BoxStyle {
        flex_direction: FlexDirection::Column,
        ..column
    };
    cells.grid.columns = vec![GridTrackSize::Auto, GridTrackSize::Length(px(10.))];
    let mut beside = style(Display::Block);
    (beside.size, beside.flex_shrink) = ([px(10.), px(50.)], 0.);
    // The size of the image in a block, a column and a row, and in a grid as wide as its content,
    // whose first column comes before it.
    type Sizes = [[f32; 2]; 3];
    let cases: [(fn(&mut BoxStyle), Sizes, [f32; 3]); 10] = [
        (|_| {}, [[0., 0.], [100., 0.], [0., 50.]], [0., 0., 0.]),
        (
            |s| s.size[0] = ALL,
            [[100., 0.], [100., 0.], [90., 50.]],
            [0., 0., 0.],
        ),
        (
            |s| s.size = [ALL, px(30.)],
            [[100., 30.], [100., 30.], [90., 30.]],
            [0., 0., 30.],
        ),
        (
            |s| s.size[0] = px(80.),
            [[80., 0.], [80., 0.], [80., 50.]],
            [80., 80., 0.],
        ),
        (
            |s| s.size[1] = px(30.),
            [[0., 30.], [100., 30.], [0., 30.]],
            [0., 0., 30.],
        ),
        (
            |s| s.min_size[0] = px(50.),
            [[50., 0.], [100., 0.], [50., 50.]],
            [50., 50., 0.],
        ),
        (
            |s| s.min_size[1] = px(45.),
            [[0., 45.], [100., 45.], [0., 50.]],
            [0., 0., 45.],
        ),
        (
            |s| (s.size[0], s.max_size[0]) = (ALL, px(30.)),
            [[30., 0.], [30., 0.], [30., 50.]],
            [0., 0., 0.],
        ),
        (
            |s| (s.size[0], s.padding) = (ALL, [px(3.); 4]),
            [[106., 6.], [106., 6.], [90., 50.]],
            [6., 12., 6.],
        ),
        (
            |s| (s.size[0], s.max_size[0]) = (px(80.), LengthValue::Percent(0.5)),
            [[50., 0.], [50., 0.], [50., 50.]],
            [80., 40., 0.],
        ),
    ];
    for (change, [in_block, in_column, in_row], [first, w, h]) in cases {
        let mut image = style(Display::Block);
        change(&mut image);
        // The general solver lays out a block or a grid around an image of automatic width, a flex
        // container around one of a least height, and a row that shrinks one.
        let given = !image.size[0].is_auto();
        let is_free = image.min_size[1].is_auto();
        let children = || {
            let mut image = host_image(image.clone());
            image.1 = Source::Unloaded;
            vec![image, node(beside.clone(), vec![])]
        };
        let mut around = style(Display::Flex);
        around.size[0] = px(100.);
        let page = |inner| node(around.clone(), vec![node(inner, children())]);
        for (inner, [w, h], is_cold) in [
            (style(Display::Block), in_block, given),
            (column.clone(), in_column, is_free),
        ] {
            let inner = BoxStyle {
                size: [px(100.), LengthValue::Auto],
                ..inner
            };
            let boxes = [
                [0., 0., 100., h + 50.],
                [0., 0., 100., h + 50.],
                [0., 0., w, h],
                [0., h, 10., 50.],
            ];
            assert_boxes(page(inner.clone()), &boxes);
            if is_cold {
                assert_cold_with_blocks(&page(inner));
            }
        }
        let [row_w, row_h] = in_row;
        let row = || node(around.clone(), children());
        let boxes = [
            [0., 0., 100., 50.],
            [0., 0., row_w, row_h],
            [row_w, 0., 10., 50.],
        ];
        assert_boxes(row(), &boxes);
        if is_free && row_w != 90. {
            assert_cold_with_flex(&row());
        }
        let boxes = [
            [0., 0., 100., 50.],
            [0., 0., first + 10., 50.],
            [0., 0., w, h],
            [first, 0., 10., 50.],
        ];
        assert_boxes(page(cells.clone()), &boxes);
        if given {
            assert_cold_with_flex(&page(cells.clone()));
        }
    }
}

/// An SVG without a `viewBox` is 300 by 150 and has no ratio. The columns of a grid as wide as its
/// content take that width where the SVG's own is a percentage.
#[test]
fn a_drawing_without_a_ratio_keeps_its_height_at_any_width() {
    // The size of the drawing in a block 100px wide, and in the grid, whose width comes first.
    type Case = (fn(&mut BoxStyle), [f32; 2], [f32; 3]);
    let cases: [Case; 5] = [
        (
            |s| s.size[0] = LengthValue::Percent(0.5),
            [50., 150.],
            [300., 150., 150.],
        ),
        (|s| s.size[0] = px(60.), [60., 150.], [60., 60., 150.]),
        (
            |s| s.size = [LengthValue::Percent(1.), px(30.)],
            [100., 30.],
            [300., 300., 30.],
        ),
        (
            |s| (s.size[0], s.min_size[0]) = (px(60.), px(350.)),
            [350., 150.],
            [350., 350., 150.],
        ),
        (
            |s| (s.size[0], s.max_size[1]) = (px(60.), px(20.)),
            [60., 20.],
            [60., 60., 20.],
        ),
    ];
    for (change, [w, h], [grid, cell_w, cell_h]) in cases {
        let page = |display, width| {
            let mut image = style(Display::Block);
            change(&mut image);
            let mut image = host_image(image);
            image.1 = Source::Drawing;
            let mut around = style(display);
            around.size[0] = width;
            node(style(Display::Block), vec![node(around, vec![image])])
        };
        let block = page(Display::Block, px(100.));
        assert_cold_with_blocks(&block);
        assert_boxes(
            block,
            &[[0., 0., 320., h], [0., 0., 100., h], [0., 0., w, h]],
        );
        let grid_page = page(Display::Grid, LengthValue::Keyword(SizeKeyword::MaxContent));
        let boxes = [
            [0., 0., 320., cell_h],
            [0., 0., grid, cell_h],
            [0., 0., cell_w, cell_h],
        ];
        assert_cold_with_blocks(&grid_page);
        assert_boxes(grid_page, &boxes);
    }
}
