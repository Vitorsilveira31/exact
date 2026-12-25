//! A containing block that loses a positioned box as it gains another box, and so lays out
//! as many as before. What it asked the box that left counts no more.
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
