//! A containing block that loses a positioned box as it gains another box, and so lays out
//! as many as before. What it asked the box that left counts no more. Nor does it where the run
//! that laid out the box in its new container was given up.
use super::*;

/// 0 root > { 1 list > { 2 row, 3 wrapper > 4 popup > 5 text, 6 hidden box }, 7 hidden row }
fn page() -> Node {
    let popup = node(positioned(Position::Absolute), vec![text(shown(), 3)]);
    let wrapper = node(shown(), vec![popup]);
    let list = vec![text(shown(), 2), wrapper, node(hidden(), vec![])];
    node(shown(), vec![node(shown(), list), text(hidden(), 2)])
}

fn shown() -> BoxStyle {
    style(Display::Block)
}

fn hidden() -> BoxStyle {
    style(Display::None)
}

fn positioned(position: Position) -> BoxStyle {
    BoxStyle {
        position,
        ..shown()
    }
}

/// `left` takes the popup from the root in the turn that shows the row. After the other
/// turns the host has the boxes of a fresh layout.
fn as_the_row_comes(left: Edit, then: Vec<Edit>) {
    let mut edits = vec![Edit::AtOnce(vec![left, Edit::Style(7, shown())])];
    edits.extend(then);
    assert_fresh(page(), &edits);
}

#[test]
fn a_hidden_popup_is_shown_in_the_flow() {
    as_the_row_comes(Edit::Style(4, hidden()), vec![Edit::Style(4, shown())]);
}

#[test]
fn a_popup_in_a_hidden_box_enters_the_flow() {
    as_the_row_comes(
        Edit::Style(3, hidden()),
        vec![Edit::Style(4, shown()), Edit::Style(3, shown())],
    );
}

#[test]
fn a_popup_in_a_hidden_box_gets_another_containing_block() {
    as_the_row_comes(
        Edit::Style(3, hidden()),
        vec![Edit::AtOnce(vec![
            Edit::Style(3, positioned(Position::Relative)),
            Edit::Text(5, 1),
        ])],
    );
}

#[test]
fn a_popup_moved_into_a_hidden_box_enters_the_flow() {
    as_the_row_comes(
        Edit::Move(4, 6, 0),
        vec![Edit::Style(4, shown()), Edit::Style(6, shown())],
    );
}

/// The box in the row is laid out twice, first to find the row's height. The root then declines the
/// other text for its automatic margin, and the records of the run go. The first layout of the box
/// must go with them: it holds the text in the popup, which the next edit changes.
#[test]
fn a_fixed_text_enters_the_flow_in_a_run_that_is_given_up() {
    let mut grows = positioned(Position::Relative);
    grows.flex_grow = 2.;
    grows.margin[0] = px(-3.);
    let mut popup = flex(FlexDirection::Row);
    popup.position = Position::Absolute;
    let popup = node(popup, vec![text(positioned(Position::Fixed), 5)]);
    let mut centered = positioned(Position::Absolute);
    centered.margin[1] = LengthValue::Auto;
    let root = BoxStyle {
        position: Position::Relative,
        ..sized(px(300.), LengthValue::Auto)
    };
    let row = row(vec![node(grows, vec![popup])]);
    let tree = node(root, vec![text(centered, 4), block(vec![row])]);
    let edits = [Edit::Style(6, shown()), Edit::Text(6, 3)];
    assert_fresh_in(ConstraintSpace::default(), tree, &edits);
}
