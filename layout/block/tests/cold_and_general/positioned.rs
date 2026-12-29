//! Absolutely positioned boxes against Chromium's.
use super::implicit_column::assert_cold_with_flex;
use super::*;

/// Content that reaches into the scrollport can be scrolled to, though its box ends before
/// it: 82px of content in 70px above a bottom edge (CSS Overflow 3 §2.2).
#[test]
fn content_of_a_box_out_of_reach_scrolls_where_it_can_be_reached() {
    let mut content = style(Display::Block);
    content.size[1] = px(82.);
    for display in [
        Display::Block,
        Display::Flex,
        Display::Grid,
        Display::GridLanes,
    ] {
        for (bottom, height, scrolled) in [(0., 70., 12), (1., 70., 11), (0., 90., 0)] {
            let mut scroller = style(display);
            scroller.position = Position::Relative;
            scroller.overflow = [Overflow::Hidden; 2];
            let mut above = style(Display::Block);
            above.position = Position::Absolute;
            above.inset[2] = px(bottom);
            above.size = [px(80.), px(height)];
            let child = node(above, vec![node(content.clone(), vec![])]);
            assert_root(
                node(scroller, vec![child]),
                |f| f.scroll.as_ref().unwrap().overflow.height,
                units(scrolled),
            );
        }
    }
}

/// A fixed box takes no room in the box around it, so it widens neither the item that holds it nor
/// the tracks (CSS Position 3 §2.1). The boxes are Chromium's and Firefox's.
#[test]
fn a_fixed_box_in_a_grid_item_does_not_widen_its_column() {
    let fixed = BoxStyle {
        position: Position::Fixed,
        size: [px(40.), px(4.)],
        ..style(Display::Block)
    };
    let mut item = style(Display::Block);
    item.size[1] = px(16.);
    let mut grid = style(Display::Grid);
    grid.grid.columns = vec![GridTrackSize::Length(px(80.)), GridTrackSize::Auto];
    let fitted = BoxStyle {
        size: [
            LengthValue::Keyword(SizeKeyword::FitContent),
            LengthValue::Auto,
        ],
        ..style(Display::Block)
    };
    let items = vec![
        node(style(Display::Block), vec![]),
        node(item, vec![node(fixed, vec![])]),
    ];
    assert_boxes(
        node(
            style(Display::Block),
            vec![node(fitted, vec![node(grid, items)])],
        ),
        &[
            [0., 0., 320., 16.],
            [0., 0., 80., 16.],
            [0., 0., 80., 16.],
            [0., 0., 80., 16.],
            [80., 0., 0., 16.],
            [80., 0., 40., 4.],
        ],
    );
}

#[test]
fn an_absolute_text_wraps_again_after_an_edit_or_a_resize() {
    for display in [Display::Block, Display::Flex, Display::Grid] {
        for inset in [[Some(0.), None, None, Some(0.)], [None; 4]] {
            let root = || absolute_texts(style(display), &[inset]);
            for width in [60., 300.] {
                let mut resized = root().0;
                resized.size[0] = px(width);
                assert_edit(root(), &[], resized);
            }
            let mut moved = root().2[0].0.clone();
            moved.inset = [px(0.), px(30.), LengthValue::Auto, LengthValue::Auto];
            assert_edit(root(), &[0], moved);
        }
    }
}

/// An absolute box without insets stands where the flow would have put it, below the margins
/// before it. Margins that collapse through the containing block move the block instead. The
/// boxes are those of Chromium and Firefox.
#[test]
fn an_absolute_box_without_insets_stands_in_the_flow() {
    let high = |height, [top, bottom]: [f32; 2]| {
        let mut s = style(Display::Block);
        s.size[1] = height;
        s.margin = [px(top), px(0.), px(bottom), px(0.)];
        s
    };
    let sized = |height: f32, margins| node(high(px(height), margins), vec![]);
    let empty = |margins| node(high(LengthValue::Auto, margins), vec![]);
    let placed = |inset: [Option<f32>; 4], margin: f32| {
        let mut s = style(Display::Block);
        s.position = Position::Absolute;
        s.size = [px(20.), px(5.)];
        s.inset = inset.map(|v| v.map_or(LengthValue::Auto, px));
        s.margin = [px(margin); 4];
        node(s, vec![])
    };
    let absolute = || placed([None; 4], 0.);
    let relative = |padding: f32, top: f32| {
        let mut s = high(LengthValue::Auto, [top, 0.]);
        s.position = Position::Relative;
        s.size[0] = px(200.);
        s.padding = [px(padding); 4];
        s
    };
    let ending = || node(style(Display::Block), vec![sized(4., [0., 20.])]);

    let after_a_margin = vec![sized(10., [0., 12.]), absolute(), sized(10., [30., 0.])];
    assert_boxes(
        node(relative(0., 0.), after_a_margin),
        &[
            [0., 0., 200., 50.],
            [0., 0., 200., 10.],
            [0., 40., 200., 10.],
            [0., 22., 20., 5.],
        ],
    );
    assert_boxes(
        node(relative(0., 0.), vec![ending(), absolute()]),
        &[
            [0., 0., 200., 24.],
            [0., 0., 200., 4.],
            [0., 0., 200., 4.],
            [0., 24., 20., 5.],
        ],
    );
    let mut higher = ending();
    higher.0 = high(px(10.), [0., 12.]);
    assert_boxes(
        node(
            relative(3., 0.),
            vec![higher, empty([14., 14.]), absolute()],
        ),
        &[
            [0., 0., 206., 30.],
            [3., 3., 200., 10.],
            [0., 0., 200., 4.],
            [3., 27., 200., 0.],
            [3., 27., 20., 5.],
        ],
    );
    let one_axis = [[None, None, None, Some(30.)], [Some(1.), None, None, None]];
    let mut children = vec![sized(10., [0., 12.])];
    children.extend(one_axis.map(|inset| placed(inset, 2.)));
    assert_boxes(
        node(relative(4., 0.), children),
        &[
            [0., 0., 208., 30.],
            [4., 4., 200., 10.],
            [32., 28., 20., 5.],
            [6., 3., 20., 5.],
        ],
    );

    let mut below = style(Display::Block);
    below.padding[0] = px(1.);
    for before in [None, Some([14., 14.])] {
        let mut children: Vec<_> = before.map(empty).into_iter().collect();
        children.extend([absolute(), sized(10., [30., 0.])]);
        let mut boxes = vec![[0., 0., 320., 41.], [0., 31., 200., 10.]];
        boxes.extend(before.map(|_| [0., 0., 200., 0.]));
        boxes.extend([[0., 0., 200., 10.], [0., 0., 20., 5.]]);
        let block = node(relative(0., 8.), children);
        assert_boxes(node(below.clone(), vec![block]), &boxes);
    }
}

/// A layout cut into small polls takes the general solvers where the fast paths need more units. The two
/// must agree in every field, for an absolute box of each display.
#[test]
fn absolute_boxes_without_insets_do_not_depend_on_the_budget() {
    let absolute = |display, margin| BoxStyle {
        position: Position::Absolute,
        margin: [margin; 4],
        ..style(display)
    };
    let displays = [Display::Block, Display::Inline, Display::Flex];
    for outer in [Display::Block, Display::Flex] {
        for margin in [px(0.), px(3.), LengthValue::Auto] {
            for display in displays {
                for inner in displays {
                    let sized = BoxStyle {
                        size: [px(40.), px(10.)],
                        ..absolute(display, margin)
                    };
                    let children = || {
                        vec![
                            node(absolute(inner, margin), vec![]),
                            text(absolute(inner, margin)),
                        ]
                    };
                    let root = node(
                        style(outer),
                        vec![
                            node(absolute(display, margin), children()),
                            node(sized, children()),
                        ],
                    );
                    let whole = solve(&root, u32::MAX);
                    for budget in [1, 7, 64] {
                        assert!(
                            solve(&root, budget) == whole,
                            "{inner:?} in {display:?} in {outer:?}, margins {margin:?}, budget {budget}"
                        );
                    }
                }
            }
        }
    }
}

/// A grid that contains its fixed children, as a transformed one does, places them in the grid
/// area they name, like absolute ones (CSS Grid 2 §10). The boxes are Chromium's and Firefox's.
#[test]
fn a_fixed_box_is_placed_in_the_grid_area_of_the_grid_that_contains_it() {
    let mut grid = columns(Display::Grid, &[80., 40.]);
    grid.contains_fixed = true;
    grid.size = [px(200.), px(30.)];
    grid.padding[0] = px(3.);
    let mut last = style(Display::Block);
    last.grid_item.placement[0] = [GridLine::Line(2), GridLine::Line(-1)];
    last.size = [LengthValue::Percent(0.5), px(10.)];
    let fixed = BoxStyle {
        position: Position::Fixed,
        ..last.clone()
    };
    let mut right = fixed.clone();
    right.inset[1] = px(5.);
    let end = BoxStyle {
        align_self: AlignSelf::End,
        ..fixed
    };
    let absolute = BoxStyle {
        position: Position::Absolute,
        ..last
    };
    let items = [right, end, absolute].map(|s| node(s, vec![])).into();
    assert_boxes(
        node(style(Display::Block), vec![node(grid, items)]),
        &[
            [0., 0., 320., 33.],
            [0., 0., 200., 33.],
            [95., 0., 20., 10.],
            [80., 23., 20., 10.],
            [80., 0., 20., 10.],
        ],
    );
}

/// Automatic margins share the space that the insets leave (CSS Positioned Layout 3, 4.2 to 4.4).
/// A box wider than that space stays at its start; one that is higher overflows it evenly.
#[test]
fn automatic_margins_centre_an_absolute_box_between_its_insets() {
    let auto = LengthValue::Auto;
    let absolute = |inset: [LengthValue; 4], margin: [LengthValue; 4], size: [f32; 2]| {
        let mut s = style(Display::Block);
        s.position = Position::Absolute;
        (s.inset, s.margin, s.size) = (inset, margin, size.map(px));
        s
    };
    let zero = [px(0.); 4];
    let mut full = absolute(zero, [auto; 4], [0., 0.]);
    full.min_size = [LengthValue::Percent(1.); 2];
    full.max_size = full.min_size;
    let mut filling = absolute(zero, [auto; 4], [0., 0.]);
    filling.size = [auto; 2];
    let crossed = [px(0.), px(150.), px(0.), px(150.)];
    let children = [
        absolute(zero, [auto; 4], [50., 40.]),
        absolute(zero, [auto; 4], [300., 140.]),
        absolute(
            [px(10.), px(20.), px(30.), px(0.)],
            [auto, px(10.), auto, auto],
            [50., 40.],
        ),
        absolute(zero, [px(0.), auto, auto, px(0.)], [50., 40.]),
        absolute([px(5.), auto, auto, px(5.)], [auto; 4], [50., 40.]),
        absolute(crossed, [auto; 4], [20., 20.]),
        full,
        filling,
    ];
    for display in [Display::Block, Display::Flex, Display::Grid] {
        let mut s = style(display);
        s.position = Position::Relative;
        s.size = [px(200.), px(100.)];
        let children = children.iter().map(|s| node(s.clone(), vec![])).collect();
        assert_boxes(
            node(s, children),
            &[
                [0., 0., 200., 100.],
                [75., 30., 50., 40.],
                [0., -20., 300., 140.],
                [120., 20., 50., 40.],
                [0., 0., 50., 40.],
                [5., 5., 50., 40.],
                [150., 40., 20., 20.],
                [0., 0., 200., 100.],
                [0., 0., 200., 100.],
            ],
        );
    }
}

/// A centred dialog: a keyword for the height is the height of the content, also where that is more
/// than the room between the insets. The boxes are those of Chromium and Firefox.
#[test]
fn an_absolute_box_with_a_height_keyword_is_as_high_as_its_content() {
    use LengthValue::{Auto, Keyword, Percent};
    use SizeKeyword::{FitContent, MaxContent, MinContent};
    let dialog = |inset: [LengthValue; 4], limits: [LengthValue; 2]| BoxStyle {
        position: Position::Absolute,
        inset,
        margin: [Auto; 4],
        size: [px(100.), Keyword(FitContent)],
        min_size: [Auto, limits[0]],
        max_size: [Auto, limits[1]],
        ..style(Display::Block)
    };
    let page = |display, height, dialog: &BoxStyle, content| {
        let mut around = style(display);
        around.position = Position::Relative;
        around.size = [px(300.), height];
        let mut inner = style(Display::Block);
        (inner.size[1], inner.flex_shrink) = (content, 0.);
        node(
            around,
            vec![node(dialog.clone(), vec![node(inner, vec![])])],
        )
    };
    let (zero, none) = ([px(0.); 4], [Auto; 2]);
    let from = |top, bottom| [top, px(0.), bottom, px(0.)];
    let cases = [
        (zero, none, px(60.), [70., 60.], 60.),
        (zero, none, px(260.), [-30., 260.], 260.),
        (zero, [Auto, px(80.)], px(120.), [60., 80.], 120.),
        (zero, [Auto, Percent(0.5)], px(120.), [50., 100.], 120.),
        (zero, [px(90.), Auto], px(60.), [55., 90.], 60.),
        (zero, [Auto, Keyword(MinContent)], px(60.), [70., 60.], 60.),
        (zero, [Keyword(MaxContent), Auto], px(60.), [70., 60.], 60.),
        (zero, none, Percent(0.5), [100., 0.], 0.),
        (from(px(30.), px(30.)), none, px(160.), [20., 160.], 160.),
        (from(Auto, px(0.)), none, px(60.), [140., 60.], 60.),
        (from(px(10.), Auto), none, px(60.), [10., 60.], 60.),
        (from(Auto, Auto), none, px(60.), [0., 60.], 60.),
    ];
    let displays = [Display::Block, Display::Flex, Display::Grid];
    let of = |own, style: BoxStyle| BoxStyle {
        display: own,
        flex_direction: FlexDirection::Column,
        ..style
    };
    for (inset, limits, content, [top, height], inner) in cases {
        for keyword in [FitContent, MaxContent, MinContent] {
            for (own, parent) in displays.into_iter().flat_map(|d| displays.map(|p| (d, p))) {
                let mut style = of(own, dialog(inset, limits));
                style.size[1] = Keyword(keyword);
                assert_boxes(
                    page(parent, px(200.), &style, content),
                    &[
                        [0., 0., 300., 200.],
                        [100., top, 100., height],
                        [0., 0., 100., inner],
                    ],
                );
            }
        }
    }
    for (own, parent) in displays.into_iter().flat_map(|d| displays.map(|p| (d, p))) {
        let style = of(own, dialog(zero, [Auto, px(80.)]));
        let root = || page(parent, px(200.), &style, px(60.));
        // The general solver lays out every grid around an absolute box.
        if parent != Display::Grid {
            assert_cold_with_flex(&root());
        }
        let edited = |content| page(parent, px(200.), &style, content).2[0].2[0].0.clone();
        assert_edit(root(), &[0, 0], edited(px(70.)));
        assert_edit(root(), &[0, 0], edited(px(120.)));
        assert_edit(root(), &[], page(parent, px(90.), &style, px(60.)).0);
        assert_edit(root(), &[0], of(own, dialog(zero, [px(90.), Auto])));
    }
}

/// A keyword for the maximum height is the automatic height (CSS Sizing 3 §3.2), which is zero in an
/// empty box. The boxes are Chromium's; Firefox takes such a maximum for none.
#[test]
fn a_keyword_maximum_leaves_an_empty_absolute_box_no_height() {
    use SizeKeyword::{FitContent, MaxContent, MinContent};
    for keyword in [FitContent, MaxContent, MinContent] {
        for display in [Display::Block, Display::Flex, Display::Grid] {
            let mut around = style(display);
            (around.position, around.size) = (Position::Relative, [px(300.), px(200.)]);
            let mut empty = style(Display::Block);
            (empty.position, empty.inset) = (Position::Absolute, [px(0.); 4]);
            empty.size = [px(100.), px(40.)];
            empty.max_size[1] = LengthValue::Keyword(keyword);
            assert_boxes(
                node(around, vec![node(empty, vec![])]),
                &[[0., 0., 300., 200.], [0., 0., 100., 0.]],
            );
        }
    }
}

/// Beside an automatic inset an automatic width shrinks to fit (CSS Positioned Layout 3, 5.1).
#[test]
fn an_absolute_box_with_children_is_as_wide_as_they_are() {
    let auto = LengthValue::Auto;
    let absolute = |display, inset: [LengthValue; 4], edit: fn(&mut BoxStyle), children| {
        let mut s = style(display);
        (s.position, s.inset) = (Position::Absolute, inset);
        edit(&mut s);
        node(s, children)
    };
    let line = |width, height| {
        let mut s = style(Display::Block);
        (s.size, s.flex_shrink) = ([width, px(height)], 0.);
        node(s, vec![])
    };
    let wide = || line(px(60.), 10.);
    let block = Display::Block;
    let left = |v| [auto, auto, auto, px(v)];
    let children = vec![
        absolute(
            block,
            [px(4.), auto, auto, px(10.)],
            |s| s.padding = [px(3.); 4],
            vec![wide()],
        ),
        absolute(
            block,
            [px(4.), px(10.), auto, auto],
            |_| (),
            vec![wide(), line(auto, 5.)],
        ),
        absolute(block, left(150.), |_| (), vec![wide()]),
        absolute(
            block,
            left(20.),
            |s| (s.min_size[0], s.margin[3]) = (px(90.), px(5.)),
            vec![wide()],
        ),
        absolute(
            Display::Flex,
            left(20.),
            |s| s.max_size[0] = px(70.),
            vec![wide(), wide()],
        ),
        absolute(
            block,
            left(20.),
            |_| (),
            vec![line(LengthValue::Percent(0.5), 10.), wide()],
        ),
    ];
    let mut s = style(block);
    (s.position, s.size) = (Position::Relative, [px(200.), px(100.)]);
    assert_boxes(
        node(s, children),
        &[
            [0., 0., 200., 100.],
            [10., 4., 66., 16.],
            [3., 3., 60., 10.],
            [130., 4., 60., 15.],
            [0., 0., 60., 10.],
            [0., 10., 60., 5.],
            [150., 0., 60., 10.],
            [0., 0., 60., 10.],
            [25., 0., 90., 10.],
            [0., 0., 60., 10.],
            [20., 0., 70., 10.],
            [0., 0., 60., 10.],
            [60., 0., 60., 10.],
            [20., 0., 60., 20.],
            [0., 0., 30., 10.],
            [0., 10., 60., 10.],
        ],
    );
}

/// The limits of a box count for the width that fits its content, whatever the box and its container
/// are. The boxes are those of Chromium and Firefox.
#[test]
fn a_box_with_limits_fits_its_content_in_a_flex_container() {
    let (auto, half) = (LengthValue::Auto, LengthValue::Percent(0.5));
    let line = |width| {
        let mut s = style(Display::Block);
        s.size = [px(width), px(10.)];
        node(s, vec![])
    };
    let content = |i| match i {
        0 => line(60.),
        1 => line(500.),
        _ => text(style(Display::Block)),
    };
    let cases = [
        (auto, auto, [60., 500., 200.], [10., 10., 16.]),
        (auto, px(120.), [60., 120., 120.], [10., 10., 32.]),
        (auto, half, [60., 154., 154.], [10., 10., 32.]),
        (px(90.), auto, [90., 500., 200.], [10., 10., 16.]),
    ];
    for (min, max, widths, heights) in cases {
        for own in [Display::Block, Display::Flex, Display::Grid] {
            for (i, (width, height)) in widths.into_iter().zip(heights).enumerate() {
                let mut around = style(Display::Flex);
                (around.position, around.box_sizing) = (Position::Relative, BoxSizing::BorderBox);
                (around.size, around.padding) = ([px(308.), px(108.)], [px(4.); 4]);
                let mut inner = style(own);
                inner.position = Position::Absolute;
                inner.inset = [px(5.), auto, auto, px(9.)];
                (inner.min_size[0], inner.max_size[0]) = (min, max);
                inner.flex_wrap = FlexWrap::Wrap;
                let root = || node(around.clone(), vec![node(inner.clone(), vec![content(i)])]);
                assert_cold_with_flex(&root());
                let tree = solve(&root(), u32::MAX);
                assert_eq!(boxes(&tree)[1], [9., 5., width, height], "{own:?} {i}");
                assert_eq!(boxes(&tree), boxes(&solve(&root(), 1)));
                let mut resized = around.clone();
                resized.size[0] = px(90.);
                assert_edit(root(), &[], resized);
                let mut edited = inner.clone();
                edited.max_size[0] = px(80.);
                assert_edit(root(), &[0], edited);
            }
        }
    }
}

/// By choice, as in Chromium, the content is a minimum of the width of an absolute box with a ratio
/// and a height, also beside a width of its own. Firefox keeps that width. In flow both do.
#[test]
fn an_absolute_box_with_a_height_and_a_ratio_is_as_wide_as_its_content() {
    let auto = LengthValue::Auto;
    let percent = LengthValue::Percent;
    for (position, wide) in [
        (Position::Absolute, 102.),
        (Position::Fixed, 102.),
        (Position::Static, 25.),
    ] {
        for display in [Display::Grid, Display::Flex, Display::Block] {
            for (size, minimum, expected) in [
                ([px(25.), px(0.)], auto, [wide, 0.]),
                ([px(25.), px(10.)], auto, [wide, 10.]),
                ([px(25.), auto], auto, [25., 25.]),
                ([px(25.), px(0.)], percent(0.05), [25., 0.]),
            ] {
                let mut inner = style(Display::Block);
                (inner.size[0], inner.flex_shrink) = (px(102.), 0.);
                let mut held = style(display);
                (held.position, held.size, held.min_size[0]) = (position, size, minimum);
                held.aspect_ratio = Some(AspectRatio::new(1., 1.));
                held.align_items = AlignItems::FlexStart;
                let mut around = style(Display::Block);
                around.position = Position::Relative;
                let [width, height] = expected;
                let line = if position == Position::Static {
                    height
                } else {
                    0.
                };
                assert_boxes(
                    node(around, vec![node(held, vec![node(inner, vec![])])]),
                    &[
                        [0., 0., 320., line],
                        [0., 0., width, height],
                        [0., 0., 102., 0.],
                    ],
                );
            }
        }
    }
    let mut held = style(Display::Block);
    (held.position, held.size) = (Position::Absolute, [px(30.), px(20.)]);
    held.aspect_ratio = Some(AspectRatio::new(16., 1.));
    let mut row = style(Display::Flex);
    row.position = Position::Relative;
    assert_boxes(
        node(row, vec![text(held)]),
        &[[0., 0., 320., 0.], [0., 0., 40., 20.]],
    );
}

/// An absolute image in a box of 100 by 80. Between two insets it keeps the size that its style, its
/// natural size of 40 by 20 and its ratio give, where another box would fill the room (CSS 2 §10.3.8,
/// §10.6.5). One that has not loaded is empty, and an SVG without a `viewBox`, 300 by 150, has
/// no ratio. The boxes are Chromium's and Firefox's.
#[test]
fn an_absolute_image_keeps_its_natural_size_between_insets() {
    const CONTENT: LengthValue = LengthValue::Keyword(SizeKeyword::MaxContent);
    let auto = LengthValue::Auto;
    let part = LengthValue::Percent;
    // What gives the size, then the size of a loaded image, of one that is not and of an SVG.
    type Case = (fn(&mut BoxStyle), [f32; 2], [f32; 2], [f32; 2]);
    let sizes: [Case; 13] = [
        (|_| {}, [40., 20.], [0., 0.], [300., 150.]),
        (
            |s| s.size[0] = LengthValue::Percent(0.5),
            [50., 25.],
            [50., 0.],
            [50., 150.],
        ),
        (|s| s.size[0] = px(60.), [60., 30.], [60., 0.], [60., 150.]),
        (|s| s.size[1] = px(30.), [60., 30.], [0., 30.], [300., 30.]),
        (
            |s| s.max_size[0] = px(30.),
            [30., 15.],
            [0., 0.],
            [30., 150.],
        ),
        // Its height is whole units, and gives the width. In Firefox a unit is 1/60 px.
        (
            |s| s.max_size[0] = px(30. + 1. / 64.),
            [30., 15.],
            [0., 0.],
            [30. + 1. / 64., 150.],
        ),
        (
            |s| s.max_size[0] = LengthValue::Percent(1.),
            [40., 20.],
            [0., 0.],
            [100., 150.],
        ),
        (
            |s| s.min_size[0] = px(50.),
            [50., 25.],
            [50., 0.],
            [300., 150.],
        ),
        (
            |s| (s.size[0], s.max_size[1]) = (px(60.), px(20.)),
            [60., 20.],
            [60., 0.],
            [60., 20.],
        ),
        (
            |s| s.max_size[1] = px(10.),
            [20., 10.],
            [0., 0.],
            [300., 10.],
        ),
        (
            |s| s.min_size[1] = px(30.),
            [60., 30.],
            [0., 30.],
            [300., 150.],
        ),
        (|s| s.size[1] = CONTENT, [40., 20.], [0., 0.], [300., 150.]),
        (
            |s| (s.size[1], s.max_size[1]) = (CONTENT, px(10.)),
            [20., 10.],
            [0., 0.],
            [300., 10.],
        ),
    ];
    let insets = [
        [auto; 4],
        [px(5.), auto, auto, px(7.)],
        [auto, px(7.), px(5.), auto],
        [px(5.), px(7.), px(5.), px(7.)],
        [part(0.1), auto, part(0.1), auto],
        [px(-20000.), auto, auto, auto],
    ];
    for (change, loaded, empty, drawn) in sizes {
        for (inset, centred) in insets
            .map(|i| (i, false))
            .into_iter()
            .chain([([px(0.); 4], true)])
        {
            let mut image = BoxStyle {
                position: Position::Absolute,
                inset,
                ..style(Display::Block)
            };
            change(&mut image);
            // The limit gives such an image its width too, which the general solver finds.
            let is_cold = !image.size[0].is_auto()
                || !image.size[1].is_auto_or_intrinsic()
                || image.min_size[1] == image.max_size[1];
            if centred {
                image.margin = [auto; 4];
            }
            for (source, [w, h]) in [
                (Source::Loaded, loaded),
                (Source::Unloaded, empty),
                (Source::Drawing, drawn),
            ] {
                // Its place on an axis between a low and a high inset; the low one wins.
                let place = |low, high, room: f32, size: f32| match [low, high].map(|v| match v {
                    LengthValue::Px(v) => Some(v),
                    LengthValue::Percent(v) => Some(v * room),
                    _ => None,
                }) {
                    _ if centred => (32. * (room - size)).floor() / 64.,
                    [Some(low), _] => low,
                    [None, Some(high)] => room - high - size,
                    [None, None] => 0.,
                };
                // Horizontally, automatic margins take no space that is not there (§10.3.8).
                let x = place(inset[3], inset[1], 100., w).max(if centred { 0. } else { -20000. });
                let y = place(inset[0], inset[2], 80., h);
                for display in [Display::Block, Display::Flex] {
                    let mut around = style(display);
                    around.position = Position::Relative;
                    around.size = [px(100.), px(80.)];
                    let mut image = super::unread_ratios::host_image(image.clone());
                    image.1 = source;
                    let root = node(style(Display::Block), vec![node(around, vec![image])]);
                    if is_cold {
                        super::implicit_column::assert_cold_with_blocks(&root);
                    }
                    assert_boxes(
                        root,
                        &[[0., 0., 320., 80.], [0., 0., 100., 80.], [x, y, w, h]],
                    );
                }
            }
        }
    }
}

/// At given sizes the limits of an image, percentages too, leave nothing to its natural size of
/// 40 by 20. The fast path lays it out as an empty box of the style. The boxes are Chromium's.
#[test]
fn an_absolute_image_with_given_sizes_keeps_its_limits() {
    let auto = LengthValue::Auto;
    let part = LengthValue::Percent;
    // The sizes, minimums, maximums and insets, then the box in one of 100 by 80. Every margin
    // is automatic.
    let shapes = [
        (
            [px(0.); 2],
            [part(1.); 2],
            [part(1.); 2],
            [px(0.); 4],
            [0., 0., 100., 80.],
        ),
        (
            [px(60.), px(30.)],
            [auto; 2],
            [part(0.5), auto],
            [px(0.); 4],
            [25., 25., 50., 30.],
        ),
        (
            [px(60.), px(30.)],
            [auto; 2],
            [auto, part(0.25)],
            [auto, px(0.), px(0.), auto],
            [40., 60., 60., 20.],
        ),
        (
            [px(10.); 2],
            [part(0.2), px(30.)],
            [auto; 2],
            [auto, auto, auto, px(5.)],
            [5., 0., 20., 30.],
        ),
        (
            [part(1.); 2],
            [auto; 2],
            [auto; 2],
            [px(0.), auto, auto, px(0.)],
            [0., 0., 100., 80.],
        ),
        (
            [part(0.5), px(30.)],
            [auto, part(0.5)],
            [px(40.), auto],
            [px(0.); 4],
            [30., 20., 40., 40.],
        ),
    ];
    for (size, min_size, max_size, inset, expected) in shapes {
        let s = BoxStyle {
            position: Position::Absolute,
            margin: [auto; 4],
            size,
            min_size,
            max_size,
            inset,
            ..style(Display::Block)
        };
        for display in [Display::Block, Display::Flex] {
            let around = |child| {
                let mut around = style(display);
                around.position = Position::Relative;
                around.size = [px(100.), px(80.)];
                node(around, vec![child])
            };
            let image = super::unread_ratios::host_image(s.clone());
            let [image, empty] = [image, node(s.clone(), vec![])]
                .map(|child| node(style(Display::Block), vec![around(child)]));
            for layout in LAYOUTS {
                assert_eq!(boxes(&layout(&image))[2], expected);
            }
            let charges = |root| solve_and_charge(root, u32::MAX).1;
            assert_eq!(charges(&image), charges(&empty), "declined {expected:?}");
        }
    }
}

/// A box between two insets of 10px in 100 by 80 fills 80 by 60, within its minimum and maximum.
/// Each limit counts without the other, on each axis. The sizes of Chromium and Firefox.
#[test]
fn a_box_between_two_insets_keeps_to_a_minimum_or_a_maximum() {
    for display in [Display::Block, Display::Flex] {
        for axis in [0, 1] {
            for (min, max, size) in [
                (None, None, [80., 60.][axis]),
                (Some(95.), None, 95.),
                (None, Some(30.), 30.),
                (Some(20.), Some(90.), [80., 60.][axis]),
            ] {
                let limit = |n: Option<f32>| n.map_or(LengthValue::Auto, px);
                let mut inner = style(Display::Block);
                inner.position = Position::Absolute;
                inner.inset = [px(10.); 4];
                inner.min_size[axis] = limit(min);
                inner.max_size[axis] = limit(max);
                let around = BoxStyle {
                    position: Position::Relative,
                    size: [px(100.), px(80.)],
                    ..style(display)
                };
                let mut expected = [10., 10., 80., 60.];
                expected[2 + axis] = size;
                let root = node(around, vec![node(inner, vec![])]);
                assert_boxes(root, &[[0., 0., 100., 80.], expected]);
            }
        }
    }
}
