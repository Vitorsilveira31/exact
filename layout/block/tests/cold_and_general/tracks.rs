//! Track sizes against Chromium's.
use super::*;

/// A text with an authored minimum counts with that minimum while its grid's intrinsic width
/// is measured, not with its longest word. (CSS Grid 2 §12.5, step 3, has the longest word.)
#[test]
fn an_authored_minimum_width_holds_while_a_grid_is_measured() {
    let text = |span, minimum| {
        let mut item = style(Display::Block);
        item.grid_item.placement[0][0] = GridLine::Span(span);
        item.min_size[0] = minimum;
        text(item)
    };
    // The 40px of the text over three columns leave 13.3px in each of the last two, past
    // the 200px of the first.
    let fitted = |minimum, width: f32, last: f32| {
        let items = vec![text(3, LengthValue::Auto), text(1, minimum)];
        assert_boxes(
            node(
                style(Display::Flex),
                vec![node(style(Display::Grid), items)],
            ),
            &[
                [0., 0., 320., 32.],
                [0., 0., width, 32.],
                [0., 0., width, 16.],
                [0., 16., last, 16.],
            ],
        );
    };
    fitted(px(0.), 226.671875, 200.);
    fitted(LengthValue::Auto, 200., 200.);
    for (minimum, width) in [(px(12.), 30.), (LengthValue::Auto, 40.)] {
        let mut narrow = style(Display::Grid);
        narrow.size[0] = px(30.);
        let grid = node(style(Display::Grid), vec![text(3, minimum)]);
        assert_boxes(
            node(narrow, vec![grid]),
            &[
                [0., 0., 30., 80.],
                [0., 0., width, 80.],
                [0., 0., width, 80.],
            ],
        );
    }
}
