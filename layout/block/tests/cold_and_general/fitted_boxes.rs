//! Boxes in a column or a block that are as wide as their content, as buttons are: `width: fit-content` with
//! a minimum in both axes, padding and a border. The boxes are those of Chromium and Firefox.
use super::implicit_column::{assert_cold_with_blocks, box_of};
use super::*;

const KINDS: [Display; 3] = [Display::Block, Display::Flex, Display::Grid];

fn fitted(display: Display) -> BoxStyle {
    let mut s = style(display);
    s.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
    s
}

fn button(display: Display) -> BoxStyle {
    let one = units(1);
    BoxStyle {
        box_sizing: BoxSizing::BorderBox,
        min_size: [px(88.), px(44.)],
        padding: [8., 12., 8., 12.].map(px),
        border: LayoutSides {
            left: one,
            right: one,
            top: one,
            bottom: one,
        },
        ..fitted(display)
    }
}

/// The item with a text of five words of 40px in it, over a box of 40 by 16, in a flex column or
/// in a block.
fn flow(display: Display, width: f32, item: BoxStyle) -> Node {
    let mut s = style(display);
    s.flex_direction = FlexDirection::Column;
    s.size[0] = px(width);
    let words = text(style(Display::Block));
    node(s, vec![node(item, vec![words]), box_of(40., 16.)])
}

/// The boxes of the item and of the text in it. The box around is as high as the item, its
/// `margins` and the box under it.
#[track_caller]
fn assert_fits(
    display: Display,
    width: f32,
    item: &BoxStyle,
    [outer, inner]: [[f32; 4]; 2],
    margins: f32,
) {
    let tree = flow(display, width, item.clone());
    assert_cold_with_blocks(&tree);
    let below = outer[3] + margins;
    let expected = [
        [0., 0., width, below + 16.],
        outer,
        inner,
        [0., below, 40., 16.],
    ];
    assert_boxes(tree, &expected);
}

const FLOWS: [Display; 2] = [Display::Block, Display::Flex];

#[test]
fn a_button_is_as_wide_as_its_title_within_the_room() {
    for display in KINDS {
        let stretched = if display == Display::Block { 16. } else { 26. };
        let sizes = [
            (320., [226., 44.], [200., stretched]),
            (150., [150., 50.], [124., 32.]),
            (90., [90., 98.], [64., 80.]),
            (50., [88., 98.], [62., 80.]),
        ];
        for (width, [w, h], [title, height]) in sizes {
            let boxes = [[0., 0., w, h], [13., 9., title, height]];
            for flow in FLOWS {
                assert_fits(flow, width, &button(display), boxes, 0.);
            }
        }
    }
}

#[test]
fn a_fitted_box_keeps_to_its_maximum_and_its_margins() {
    for display in KINDS {
        let mut widest = fitted(display);
        widest.size[0] = LengthValue::Keyword(SizeKeyword::MaxContent);
        let mut most = fitted(display);
        most.max_size[0] = px(90.);
        let mut spaced = fitted(display);
        spaced.margin = [0., 10., 5., 20.].map(px);
        let mut pushed = fitted(display);
        pushed.margin[3] = LengthValue::Auto;
        let cases = [
            (90., widest, [0., 200., 16.], 0.),
            (320., most, [0., 90., 48.], 0.),
            (220., spaced, [20., 190., 32.], 5.),
            (220., pushed, [20., 200., 16.], 0.),
        ];
        for (width, item, [x, w, h], margins) in cases {
            let boxes = [[x, 0., w, h], [0., 0., w, h]];
            for flow in FLOWS {
                assert_fits(flow, width, &item, boxes, margins);
            }
        }
    }
}

/// A parent that the general solver lays out asks for the button without giving it a width.
#[test]
fn a_button_that_nothing_gives_a_width_is_as_wide_as_its_title() {
    for display in KINDS {
        let stretched = if display == Display::Block { 16. } else { 26. };
        let words = text(style(Display::Block));
        let expected = [[0., 0., 226., 44.], [13., 9., 200., stretched]];
        assert_boxes(node(button(display), vec![words]), &expected);
    }
}

/// A `max-content` width on either box keeps the text on one line, however narrow the room is.
#[test]
fn a_box_as_wide_as_another_that_fits_its_content_holds_it() {
    let keywords = [SizeKeyword::FitContent, SizeKeyword::MaxContent].map(LengthValue::Keyword);
    let unbroken = (220., 200., 16.);
    for display in KINDS {
        for outer_width in keywords {
            for inner_width in keywords {
                for (width, broken) in [
                    (320., unbroken),
                    (150., (150., 130., 32.)),
                    (50., (60., 40., 80.)),
                ] {
                    let fits = [outer_width, inner_width] == [keywords[0]; 2];
                    let (w, title, h) = if fits { broken } else { unbroken };
                    let mut outer = fitted(Display::Block);
                    outer.size[0] = outer_width;
                    outer.padding = [0., 4., 0., 4.].map(px);
                    let mut inner = fitted(display);
                    inner.size[0] = inner_width;
                    inner.padding = [0., 6., 0., 6.].map(px);
                    let mut page = style(Display::Block);
                    page.size[0] = px(width);
                    let button = node(inner, vec![text(style(Display::Block))]);
                    let tree = node(page, vec![node(outer, vec![button, box_of(40., 16.)])]);
                    assert_cold_with_blocks(&tree);
                    let expected = [
                        [0., 0., width, h + 16.],
                        [0., 0., w, h + 16.],
                        [4., 0., w - 8., h],
                        [6., 0., title, h],
                        [4., h, 40., 16.],
                    ];
                    assert_boxes(tree, &expected);
                }
            }
        }
    }
}
