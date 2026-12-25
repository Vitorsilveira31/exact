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
