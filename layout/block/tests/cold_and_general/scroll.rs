//! Scroll extents of block content against Chromium's.
use super::*;

/// A negative margin that collapses out of a child takes its part of the end padding, as one
/// of the child's own does: 16px of text, 6px less and 5px of padding.
#[test]
fn a_collapsed_negative_margin_shortens_the_scroll_extent() {
    let extent = |padding, own, nested, scrolled| {
        let mut scroller = style(Display::Block);
        scroller.overflow = [Overflow::Hidden; 2];
        scroller.padding[2] = px(padding);
        let mut wrapper = style(Display::Block);
        wrapper.margin[2] = px(own);
        let mut last = style(Display::Block);
        last.margin[2] = px(nested);
        assert_root(
            node(scroller, vec![node(wrapper, vec![text(last)])]),
            |f| f.scroll.as_ref().unwrap().overflow.height,
            units(scrolled),
        );
    };
    extent(5., -6., 0., 16);
    extent(5., 0., -6., 16);
    extent(5., -2., -6., 16);
    extent(15., 0., -6., 25);
    extent(5., 0., 6., 27);
}
