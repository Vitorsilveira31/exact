//! A box that gets another display, or comes into the flow or leaves it, has the content width of
//! what it is now.
use super::*;

/// A row with a panel that holds an empty box and a text. As a block or a grid the panel is as wide
/// as the wider of them, and as a row as wide as both.
fn scene(panel: BoxStyle) -> Node {
    let start = BoxStyle {
        align_items: AlignItems::FlexStart,
        ..column()
    };
    let words = node(style(Display::Block), vec![text(style(Display::Block), 6)]);
    let inside = vec![node(sized(px(10.), LengthValue::Auto), vec![]), words];
    let row = node(style(Display::Flex), vec![node(panel, inside)]);
    node(start, vec![row])
}

/// The width that the panel had as an absolute block does not count for a row in the flow, though
/// both ask for it in the same words.
#[test]
fn a_box_with_another_display_and_position_has_the_width_of_its_new_content() {
    let kinds = [Display::Block, Display::Flex, Display::Grid, Display::None];
    let panels: Vec<_> = (kinds.iter())
        .flat_map(|&display| {
            [Position::Static, Position::Absolute].map(|position| BoxStyle {
                position,
                size: [LengthValue::Auto, px(30.)],
                ..style(display)
            })
        })
        .collect();
    for before in &panels {
        for after in &panels {
            let there_and_back = [after, before].map(|s| Edit::Style(2, s.clone()));
            assert_fresh(scene(before.clone()), &there_and_back);
        }
    }
}
