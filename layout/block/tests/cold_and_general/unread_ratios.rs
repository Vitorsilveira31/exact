//! Boxes with a ratio whose two sizes are lengths.
use super::*;

/// Leaves and containers of the style in the container, each beside a box of 30 by 70.
fn inside(container: &BoxStyle, inner: &BoxStyle) -> Vec<Node> {
    let tall = || node(sized([30., 70.]), vec![]);
    let mut flex = inner.clone();
    flex.display = Display::Flex;
    let items = [
        node(inner.clone(), vec![]),
        text(inner.clone()),
        node(inner.clone(), vec![tall()]),
        node(flex, vec![tall()]),
    ];
    items
        .into_iter()
        .map(|item| node(container.clone(), vec![item, tall()]))
        .collect()
}

fn sized(size: [f32; 2]) -> BoxStyle {
    let mut s = style(Display::Block);
    s.size = size.map(px);
    s
}

fn square(size: [f32; 2]) -> BoxStyle {
    let mut s = sized(size);
    s.aspect_ratio = Some(AspectRatio::new(1., 1.));
    s
}

#[test]
fn a_ratio_changes_nothing_in_a_block_or_grid_where_both_sizes_are_given() {
    let mut fractions = style(Display::Grid);
    fractions.grid.columns = vec![GridTrackSize::Fr(1.); 2];
    let mut automatic = style(Display::Grid);
    automatic.grid.columns = vec![GridTrackSize::Auto; 2];
    automatic.justify_content = JustifyContent::Start;
    let containers = [
        style(Display::Block),
        fractions,
        automatic,
        columns(Display::Grid, &[10., 60.]),
    ];
    for size in [[40., 16.], [16., 40.], [60., 90.]] {
        for sizing in [BoxSizing::BorderBox, BoxSizing::ContentBox] {
            let [with, without] = [square(size), sized(size)].map(|mut s| {
                s.box_sizing = sizing;
                s.padding[3] = px(6.);
                s
            });
            assert!(!with.uses_ratio());
            for container in &containers {
                let pairs = inside(container, &with).into_iter();
                for (a, b) in pairs.zip(inside(container, &without)) {
                    for layout in LAYOUTS {
                        assert_eq!(boxes(&layout(&a)), boxes(&layout(&b)), "{size:?}");
                    }
                    let charges = |root| solve_and_charge(root, u32::MAX).1;
                    assert_eq!(charges(&a), charges(&b), "the fast path declined {size:?}");
                }
            }
        }
    }
}

/// The natural size and ratio of an image decide nothing then either.
#[test]
fn an_image_with_both_sizes_is_as_simple_as_an_empty_box() {
    let mut automatic = style(Display::Grid);
    automatic.grid.columns = vec![GridTrackSize::Auto; 2];
    automatic.justify_content = JustifyContent::Start;
    automatic.align_items = AlignItems::Center;
    let mut stretched = columns(Display::Grid, &[10., 60.]);
    stretched.align_items = AlignItems::Stretch;
    stretched.grid_container.justify_items = GridAlignment::Standard(AlignSelf::Stretch);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let mut around = style(Display::Flex);
    around.align_items = AlignItems::Baseline;
    let containers = [
        style(Display::Block),
        automatic,
        stretched,
        style(Display::Flex),
        column,
    ];
    let places: [fn(&mut BoxStyle); 4] = [
        |_| (),
        |s| s.flex_grow = 1.,
        // One under the image's size asks for its minimum, which reads the ratio.
        |s| s.flex_basis = px(100.),
        |s| (s.position, s.inset[2]) = (Position::Absolute, px(5.)),
    ];
    for container in &containers {
        let mut container = container.clone();
        container.position = Position::Relative;
        for size in [[40., 16.], [16., 40.], [60., 90.]] {
            for (at, place) in places.iter().enumerate() {
                let mut s = sized(size);
                s.padding[3] = px(6.);
                s.margin = [-4., 8., -4., 0.].map(px);
                place(&mut s);
                let [with, without] = [image(s.clone()), node(s.clone(), vec![])].map(|item| {
                    let beside = [[30., 70.], size].map(|size| node(sized(size), vec![]));
                    node(
                        container.clone(),
                        [item].into_iter().chain(beside).collect(),
                    )
                });
                let charges = |root| solve_and_charge(root, u32::MAX).1;
                assert_eq!(
                    charges(&with),
                    charges(&without),
                    "{:?} {size:?} {at}",
                    container.display
                );
                let row = node(around.clone(), vec![with, node(sized([10., 50.]), vec![])]);
                let [whole, stepped, turn] = LAYOUTS.map(|layout| boxes(&layout(&row)));
                assert_eq!(
                    [&whole, &turn],
                    [&stepped; 2],
                    "{:?} {size:?} {at}",
                    container.display
                );
                for auto in 0..2 {
                    let mut edited = image(s.clone()).0;
                    edited.size[auto] = LengthValue::Auto;
                    let inner = vec![image(s.clone()), node(sized([30., 70.]), vec![])];
                    assert_edit(node(container.clone(), inner), &[0], edited);
                }
            }
        }
    }
}

/// [`image`] as the engine makes it: only its source has the ratio.
pub(super) fn host_image(s: BoxStyle) -> Node {
    let mut image = image(s);
    image.0.aspect_ratio = None;
    image
}

/// Nor do they in a flex container where the sizes are percentages or have limits.
#[test]
fn a_flex_item_image_with_both_sizes_can_have_limits() {
    let [auto, all, half] = [
        LengthValue::Auto,
        LengthValue::Percent(1.),
        LengthValue::Percent(0.5),
    ];
    let none = [auto; 2];
    let shapes = [
        ([all, px(40.)], [auto, px(0.)], none),
        ([all, px(40.)], [px(90.), auto], none),
        ([px(70.), px(40.)], [auto, px(40.)], [half, px(30.)]),
        ([px(0.), half], [half, half], [all, all]),
    ];
    for direction in [FlexDirection::Row, FlexDirection::Column] {
        for wrap in [FlexWrap::Nowrap, FlexWrap::Wrap] {
            let mut container = style(Display::Flex);
            container.flex_direction = direction;
            container.flex_wrap = wrap;
            container.size = [px(120.), px(90.)];
            for (size, min_size, max_size) in shapes {
                let mut s = style(Display::Block);
                (s.size, s.min_size, s.max_size) = (size, min_size, max_size);
                s.flex_shrink = 0.;
                let beside = || node(sized([30., 20.]), vec![]);
                let [with, without] = [host_image(s.clone()), node(s.clone(), vec![])]
                    .map(|item| node(container.clone(), vec![item, beside()]));
                let shape = format!("{direction:?} {wrap:?} {size:?}");
                let [whole, stepped, turn] = LAYOUTS.map(|layout| boxes(&layout(&with)));
                assert_eq!([&whole, &turn], [&stepped; 2], "{shape}");
                let charges = |root| solve_and_charge(root, u32::MAX).1;
                assert_eq!(charges(&with), charges(&without), "declined {shape}");
                let edits: [fn(&mut BoxStyle); 4] = [
                    |s| s.size[0] = px(25.),
                    |s| s.max_size[0] = px(20.),
                    |s| s.size[1] = LengthValue::Auto,
                    |s| s.flex_shrink = 1.,
                ];
                for edit in edits {
                    let mut edited = host_image(s.clone()).0;
                    edit(&mut edited);
                    let row = node(container.clone(), vec![host_image(s.clone()), beside()]);
                    assert_edit(row, &[0], edited);
                }
            }
        }
    }
}

/// The size that is left open follows from the other, or both are natural (CSS Images 3 §4.3).
/// The fast path works them out: the layout costs what an empty box of the size costs.
#[test]
fn a_flex_item_image_has_the_size_its_ratio_gives() {
    let auto = LengthValue::Auto;
    let none = [auto; 2];
    let [all, half] = [1., 0.5].map(LengthValue::Percent);
    let [row, column] = [FlexDirection::Row, FlexDirection::Column];
    // The image is 40 by 20, in 120 by 90.
    let shapes = [
        (row, none, none, [40., 20.]),
        (row, [all, auto], none, [120., 60.]),
        (row, [auto, px(30.)], none, [60., 30.]),
        (row, [auto, half], none, [90., 45.]),
        (row, none, [px(30.), auto], [30., 15.]),
        (row, [px(200.), auto], [all, auto], [120., 60.]),
        (row, [px(60.), auto], [auto, px(10.)], [60., 10.]),
        (column, none, none, [40., 20.]),
        (column, [half, auto], none, [60., 30.]),
        (column, [auto, px(30.)], none, [60., 30.]),
        (column, [auto, px(30.)], [px(50.), auto], [50., 30.]),
        (column, none, [px(30.), auto], [30., 15.]),
    ];
    for (direction, size, max_size, expected) in shapes {
        let mut container = style(Display::Flex);
        container.flex_direction = direction;
        container.align_items = AlignItems::Center;
        container.size = [px(120.), px(90.)];
        let item = |mut s: BoxStyle| {
            s.flex_shrink = 0.;
            s
        };
        let mut s = item(style(Display::Block));
        (s.size, s.max_size) = (size, max_size);
        let beside = || node(sized([30., 20.]), vec![]);
        let [with, without] = [host_image(s.clone()), node(item(sized(expected)), vec![])]
            .map(|item| node(container.clone(), vec![item, beside()]));
        let shape = format!("{direction:?} {size:?} {max_size:?}");
        for layout in LAYOUTS {
            assert_eq!(boxes(&layout(&with)), boxes(&layout(&without)), "{shape}");
        }
        let charges = |root| solve_and_charge(root, u32::MAX).1;
        assert_eq!(charges(&with), charges(&without), "declined {shape}");
        // A stretched image of automatic width reads a height that its row gets.
        let edits: [fn(&mut BoxStyle); 3] = [
            |s| s.size[1] = px(70.),
            |s| s.size = [px(70.), LengthValue::Auto],
            |s| s.min_size[1] = px(110.),
        ];
        for align in [AlignItems::Center, AlignItems::Stretch] {
            let mut container = container.clone();
            container.align_items = align;
            container.size[1] = auto;
            for edit in edits {
                let mut edited = container.clone();
                edit(&mut edited);
                let items = vec![host_image(s.clone()), beside()];
                assert_edit(node(container.clone(), items), &[], edited);
            }
        }
    }
}

/// The height that a row gets from a higher box beside it is definite: a stretched image in it
/// is as wide as its ratio makes that height (CSS Flexbox 1 §9.8). Chromium's sizes.
#[test]
fn a_stretched_image_reads_the_height_its_row_gets() {
    let mut fractions = style(Display::Grid);
    fractions.grid.columns = vec![GridTrackSize::Fr(1.); 2];
    for around in [style(Display::Flex), fractions] {
        for (width, expected) in [(LengthValue::Auto, 140.), (px(30.), 30.)] {
            let mut s = style(Display::Block);
            s.size[0] = width;
            let row = node(style(Display::Flex), vec![host_image(s)]);
            let tree = node(around.clone(), vec![row, node(sized([30., 70.]), vec![])]);
            for layout in LAYOUTS {
                let [_, _, width, height] = boxes(&layout(&tree))[2];
                assert_eq!([width, height], [expected, 70.], "{:?}", around.display);
            }
        }
    }
}

/// In a row that is too narrow, an image shrinks to its natural width, or to the width that its
/// ratio gives its height, but no further (CSS Flexbox 1 §4.5).
#[test]
fn a_shrinking_image_keeps_its_automatic_minimum() {
    let mut row = style(Display::Flex);
    row.size[0] = px(15.);
    for (size, width) in [([60., 10.], 20.), ([60., 40.], 60.), ([30., 40.], 30.)] {
        let tree = node(row.clone(), vec![image(sized(size))]);
        for layout in LAYOUTS {
            assert_eq!(boxes(&layout(&tree))[1][2], width, "{size:?}");
        }
    }
    for (width, direction) in [
        (15., FlexDirection::Row),
        (100., FlexDirection::Row),
        (100., FlexDirection::Column),
    ] {
        row.size = [px(width), px(25.)];
        row.flex_direction = direction;
        for basis in [LengthValue::Auto, px(5.), px(40.)] {
            for size in [[60., 10.], [60., 40.], [30., 40.]] {
                let mut s = sized(size);
                s.flex_basis = basis;
                let grown = BoxStyle {
                    flex_grow: 1.,
                    ..s.clone()
                };
                let tree = node(row.clone(), vec![image(s), image(grown)]);
                let [fast, general, turn] = LAYOUTS.map(|layout| boxes(&layout(&tree)));
                assert_eq!([&fast, &turn], [&general; 2], "{width} {basis:?} {size:?}");
            }
        }
    }
}

/// The automatic minimum of a flex item is its own size, or less where its content and the size
/// from its ratio are both less (CSS Flexbox 1 §4.5, CSS Sizing 4 §5.1). Chromium's and
/// Firefox's sizes.
#[test]
fn a_ratio_holds_a_flex_item_with_both_sizes_to_its_minimum() {
    let mut row = style(Display::Flex);
    row.size[0] = px(50.);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    column.size[1] = px(30.);
    // The item's size without children, then around a box of 30 by 70.
    for (container, size, empty, filled) in [
        (&row, [16., 40.], [16., 40.], [16., 40.]),
        (&row, [60., 90.], [60., 90.], [60., 90.]),
        (&row, [40., 40.], [40., 40.], [40., 40.]),
        (&column, [40., 16.], [40., 16.], [40., 16.]),
        (&column, [16., 40.], [16., 16.], [16., 40.]),
        (&column, [60., 90.], [60., 60.], [60., 70.]),
    ] {
        for basis in [LengthValue::Auto, px(16.)] {
            let mut item = square(size);
            item.flex_basis = basis;
            let trees = inside(container, &item);
            for (tree, expected) in [(&trees[0], empty), (&trees[2], filled), (&trees[3], filled)] {
                for layout in LAYOUTS {
                    let [_, _, width, height] = boxes(&layout(tree))[1];
                    assert_eq!([width, height], expected, "{size:?} {basis:?}");
                }
            }
        }
    }
}

/// So is the width that the item gives a row sized to its content. Chromium's and Firefox's.
#[test]
fn a_row_is_as_wide_as_the_ratio_holds_its_items() {
    let mut automatic = style(Display::Grid);
    automatic.grid.columns = vec![GridTrackSize::Auto];
    automatic.justify_content = JustifyContent::Start;
    for basis in [LengthValue::Auto, px(0.)] {
        let mut item = square([60., 90.]);
        item.flex_basis = basis;
        let row = node(style(Display::Flex), vec![node(item, vec![])]);
        assert_boxes(
            node(automatic.clone(), vec![row]),
            &[[0., 0., 320., 90.], [0., 0., 60., 90.], [0., 0., 60., 90.]],
        );
    }
}

/// Every size and limit counts again once an edit gives the ratio something to decide.
#[test]
fn every_path_lays_out_a_ratio_beside_one_size_or_a_limit() {
    let mut row = style(Display::Flex);
    row.size[0] = px(50.);
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let edits: [fn(&mut BoxStyle); 6] = [
        |s| s.size[0] = LengthValue::Auto,
        |s| s.size[1] = LengthValue::Auto,
        |s| s.min_size[0] = px(70.),
        |s| s.max_size[1] = px(20.),
        |s| s.flex_basis = LengthValue::Percent(0.5),
        |s| s.size[1] = LengthValue::Percent(0.5),
    ];
    for container in [
        style(Display::Block),
        row,
        column,
        columns(Display::Grid, &[60., 60.]),
    ] {
        for edit in edits {
            let mut item = square([40., 16.]);
            edit(&mut item);
            assert!(item.uses_ratio());
            for tree in inside(&container, &item) {
                let [fast, general, turn] = LAYOUTS.map(|layout| boxes(&layout(&tree)));
                assert_eq!([&fast, &turn], [&general; 2]);
            }
        }
    }
}

/// An image that lacks one of its sizes takes it from its host, whatever its alignment.
#[test]
fn every_path_lays_out_an_image_that_its_host_sizes() {
    let mut stretched = columns(Display::Grid, &[60., 60.]);
    stretched.align_items = AlignItems::Stretch;
    let sizes = [LengthValue::Auto, px(30.), LengthValue::Percent(0.5)];
    let sizes = sizes.map(|w| [LengthValue::Auto, px(16.)].map(|h| [w, h]));
    for container in [style(Display::Block), style(Display::Flex), stretched] {
        for size in sizes.into_iter().flatten() {
            for ratio_from_host in [false, true] {
                let mut item = image(style(Display::Block));
                item.0.size = size;
                item.0.aspect_ratio = item.0.aspect_ratio.filter(|_| ratio_from_host);
                item.0.leaf_sizing = LeafSizing::Replaced { ratio_from_host };
                let tree = node(
                    container.clone(),
                    vec![item, node(square([9., 50.]), vec![])],
                );
                let [fast, general, turn] = LAYOUTS.map(|layout| boxes(&layout(&tree)));
                assert_eq!([&fast, &turn], [&general; 2], "{size:?} {ratio_from_host}");
            }
        }
    }
}

/// As in Chromium, though both of its sizes are given.
#[test]
fn an_absolute_box_with_a_ratio_is_as_wide_as_its_content() {
    for container in [style(Display::Block), style(Display::Flex)] {
        for ratio in [false, true] {
            let mut s = square([22., 38.]);
            s.aspect_ratio = s.aspect_ratio.filter(|_| ratio);
            s.position = Position::Absolute;
            let inside = node(sized([71., 10.]), vec![]);
            let mut around = container.clone();
            around.position = Position::Relative;
            let tree = node(around, vec![node(s, vec![inside])]);
            for layout in LAYOUTS {
                let width = if ratio { 71. } else { 22. };
                assert_eq!(boxes(&layout(&tree))[1][2..], [width, 38.]);
            }
        }
    }
}

/// A line of a wrapping column stretches the image after its width gave it a height.
#[test]
fn a_wrapping_column_stretches_an_image_that_keeps_its_height() {
    for (align, width) in [(AlignItems::Stretch, 320.), (AlignItems::Center, 86.)] {
        let mut s = style(Display::Block);
        s.min_size[0] = px(86.);
        let mut column = style(Display::Flex);
        (column.flex_direction, column.flex_wrap) = (FlexDirection::Column, FlexWrap::Wrap);
        column.align_items = align;
        let tree = node(
            style(Display::Block),
            vec![node(column, vec![host_image(s)])],
        );
        for layout in LAYOUTS {
            let [_, _, w, h] = boxes(&layout(&tree))[2];
            assert_eq!([w, h], [width, 43.], "{align:?}");
        }
    }
}

/// At half its width an image is lower, so a wrapping column at its content height is lower than
/// its items were, and breaks once its row stretches it to that height. The boxes are Chromium's.
#[test]
fn a_wrapping_column_breaks_at_the_height_that_a_narrower_image_leaves() {
    let half = LengthValue::Percent(0.5);
    let sizes = [(half, LengthValue::Auto), (LengthValue::Auto, half)];
    // The column's width, the image's, and where the box beside it starts.
    let expected = [
        ([10., 5.], [[50., 25., 32.5]; 2]),
        ([30., 20.], [[70., 35., 37.5]; 2]),
        ([60., 20.], [[100., 50., 50.], [100., 40., 40.]]),
    ];
    for (beside, widths) in expected {
        for ((width, max_width), [column_width, image, at]) in sizes.into_iter().zip(widths) {
            let mut s = style(Display::Block);
            (s.size[0], s.max_size[0]) = (width, max_width);
            let mut column = style(Display::Flex);
            (column.flex_direction, column.flex_wrap) = (FlexDirection::Column, FlexWrap::Wrap);
            column.flex_shrink = 0.;
            let column = node(column, vec![host_image(s), node(sized(beside), vec![])]);
            let row = || style(Display::Flex);
            let tree = node(row(), vec![node(row(), vec![column])]);
            for boxes in LAYOUTS.map(|layout| boxes(&layout(&tree))) {
                let [.., column, picture, next] = &boxes[..] else {
                    unreachable!()
                };
                assert_eq!(
                    column[2], column_width,
                    "{width:?} {max_width:?} {beside:?}"
                );
                assert_eq!(picture[2..], [image, image / 2.]);
                assert_eq!(next[..2], [at, 0.]);
            }
        }
    }
}

/// A column as wide as its content does not count an image at the width that follows from its
/// `flex-basis` (CSS Flexbox 1 §9.9.2).
#[test]
fn a_flex_basis_does_not_narrow_the_column_around_an_image() {
    for basis in [LengthValue::Px(0.), LengthValue::Px(20.), LengthValue::Auto] {
        for height in [LengthValue::Auto, LengthValue::Px(15.)] {
            for align in [
                AlignItems::Center,
                AlignItems::FlexStart,
                AlignItems::Stretch,
            ] {
                let mut s = style(Display::Block);
                (s.flex_basis, s.size[1]) = (basis, height);
                s.overflow = [Overflow::Hidden; 2];
                let mut column = style(Display::Flex);
                (column.flex_direction, column.align_items) = (FlexDirection::Column, align);
                let column = node(column, vec![host_image(s)]);
                let tree = node(style(Display::Flex), vec![column]);
                let [general, others @ ..] = LAYOUTS.map(|layout| boxes(&layout(&tree)));
                for other in others {
                    assert_eq!(other, general, "{basis:?} {height:?} {align:?}");
                }
            }
        }
    }
}
