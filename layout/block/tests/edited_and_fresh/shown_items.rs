//! What a line reads of an item that the item's layout does not show. A resize records it, so an
//! edit that leaves that layout as it was still reaches the line.
use super::wrapping_columns::UNBROKEN;
use super::*;

fn root(width: f32) -> Edit {
    Edit::Style(0, sized(px(width), LengthValue::Auto))
}

/// A text of 120px gets no narrower while it is one word, and shrinks with its row once it can
/// break. On one line it is as wide as before.
#[test]
fn a_text_shrinks_with_its_row_once_its_word_breaks() {
    let [unbroken, broken] = UNBROKEN.map(|words| move || Edit::Text(2, words));
    for [first, resized, narrower] in [[100., 108., 90.], [320., 310., 100.]] {
        let words = text(style(Display::Block), UNBROKEN[0]);
        let line = node(flex(FlexDirection::Row), vec![words]);
        let page = node(sized(px(first), LengthValue::Auto), vec![line]);
        let edits = [
            root(resized),
            broken(),
            unbroken(),
            root(first),
            Edit::AtOnce(vec![broken(), root(narrower)]),
            unbroken(),
        ];
        assert_fresh(page, &edits);
    }
}

/// Two lines share the height of their row by what their items need, and stretch the items to it.
/// A text that gets more lines at its width takes room from the other line.
#[test]
fn a_stretched_text_that_gets_higher_takes_room_from_the_next_line() {
    let [unbroken, broken] = UNBROKEN.map(|words| Edit::Text(2, words));
    let line = BoxStyle {
        flex_wrap: FlexWrap::Wrap,
        size: [LengthValue::Auto, px(60.)],
        ..flex(FlexDirection::Row)
    };
    let words = text(sized(px(70.), LengthValue::Auto), UNBROKEN[0]);
    let line = node(line, vec![words, node(sized(px(90.), px(10.)), vec![])]);
    let page = node(sized(px(100.), LengthValue::Auto), vec![line]);
    assert_fresh(page, &[root(108.), broken, unbroken]);
}
