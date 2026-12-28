//! Boxes asked for their max-content width and then, where that is too wide, for both widths.
use super::*;

/// The work for a page of this width around a fitted column around `inside`.
fn work(inside: Node, width: f32) -> u32 {
    let column = |s: BoxStyle| BoxStyle {
        flex_direction: FlexDirection::Column,
        ..s
    };
    let mut page = column(style(Display::Flex));
    page.size[0] = px(width);
    let mut fitted = column(style(Display::Flex));
    [fitted.margin[1], fitted.margin[3]] = [LengthValue::Auto; 2];
    let page = node(page, vec![node(fitted, vec![inside])]);
    let (tree, work) = solve_and_charge(&page, u32::MAX);
    for layout in LAYOUTS {
        assert_eq!(boxes(&layout(&page)), boxes(&tree));
    }
    work
}

/// The general solvers of a grid and of a block find both widths at once, so the second question
/// takes no more work however much the box holds.
#[test]
fn a_box_that_the_general_solver_measured_is_not_measured_again() {
    let sized = |width| {
        let mut s = style(Display::Block);
        s.size = [px(width), px(10.)];
        s
    };
    // The fast path declines both: the height of a row can widen an item of the grid by its ratio,
    // and the block has floats around blocks.
    let grid = |count| {
        let mut grid = style(Display::Grid);
        let share = (GridTrackSize::Length(px(0.)), GridTrackSize::Fr(1.));
        grid.grid.columns = vec![GridTrackSize::MinMax(Box::new(share)); 4];
        let mut item = style(Display::Block);
        item.size[0] = LengthValue::Percent(1.);
        item.aspect_ratio = Some(AspectRatio::new(1., 1.));
        let item = |_| node(item.clone(), vec![node(sized(25.), vec![])]);
        (node(grid, (0..count).map(item).collect()), 100.)
    };
    let block = |count| {
        let mut float = sized(30.);
        float.float = FloatSide::Left;
        let inside = || node(style(Display::Block), vec![text(style(Display::Block))]);
        let float = |_| node(float.clone(), vec![inside()]);
        let floats = (0..count).map(float).collect();
        (node(style(Display::Block), floats), count as f32 * 30.)
    };
    let measured: [&dyn Fn(usize) -> (Node, f32); 2] = [&grid, &block];
    for held in measured {
        let again = [8, 32].map(|count| {
            let at = |less| {
                let (inside, content) = held(count);
                work(inside, content - less)
            };
            at(1.) - at(0.)
        });
        assert_eq!(again[0], again[1]);
    }
}

/// A text gives a lower bound where only its max-content width is asked, so it is asked again. Its
/// longest word is 40px wide.
#[test]
fn a_text_wider_than_its_column_is_asked_for_its_longest_word() {
    let mut page = style(Display::Flex);
    page.flex_direction = FlexDirection::Column;
    page.align_items = AlignItems::Center;
    page.size[0] = px(30.);
    let page = node(page, vec![text(style(Display::Block))]);
    for budget in [u32::MAX, 1, 2, 3, 4] {
        assert_eq!(boxes(&solve(&page, budget))[1][2], 40., "{budget}");
    }
}
