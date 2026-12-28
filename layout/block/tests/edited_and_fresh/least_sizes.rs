//! Resizes of a line whose item has a flex base size and an automatic minimum (CSS Flexbox 1
//! §4.5). They cost what they do with a minimum that is given.
use super::wrapping_columns::UNBROKEN;
use super::*;

fn root(width: f32, height: f32) -> Edit {
    Edit::Style(0, sized(px(width), px(height)))
}

/// A title in a row, beside boxes that shrink and boxes that do not.
#[test]
fn a_text_with_a_basis_shrinks_to_its_longest_word() {
    let page = |basis, minimum, shrink| {
        let title = BoxStyle {
            flex_grow: 1.,
            flex_basis: px(basis),
            min_size: [minimum, LengthValue::Auto],
            ..style(Display::Block)
        };
        let icon = BoxStyle {
            flex_shrink: shrink,
            ..sized(px(90.), px(20.))
        };
        let icon = || node(icon.clone(), vec![]);
        let line = node(
            flex(FlexDirection::Row),
            vec![text(title, 5), icon(), icon()],
        );
        node(style(Display::Block), vec![line])
    };
    let widths = || [300., 220., 150., 120., 60., 180., 400.].map(|width| root(width, 100.));
    for basis in [0., 30., 150.] {
        for shrink in [0., 1.] {
            let mut edits = Vec::from(widths());
            edits.insert(4, Edit::Text(2, 9));
            assert_fresh(page(basis, LengthValue::Auto, shrink), &edits);
            let [measured, given] = [LengthValue::Auto, px(40.)]
                .map(|minimum| assert_fresh(page(basis, minimum, shrink), &widths())[0].clone());
            assert_eq!(measured, given, "{basis} {shrink}");
        }
    }
}

/// A growing column in a column. Its content fits the height it gets, or is taller.
#[test]
fn a_column_with_a_basis_is_at_least_as_high_as_its_content() {
    let page = |basis, minimum, height| {
        let growing = BoxStyle {
            flex_grow: 1.,
            flex_basis: basis,
            min_size: [LengthValue::Auto, minimum],
            padding: [px(3.); 4],
            ..flex(FlexDirection::Column)
        };
        let around = BoxStyle {
            size: [LengthValue::Auto, LengthValue::Percent(1.)],
            ..flex(FlexDirection::Column)
        };
        let banner = || node(sized(px(60.), px(30.)), vec![]);
        let words = |n| text(style(Display::Block), n);
        let inside = node(sized(LengthValue::Auto, height), vec![words(9)]);
        let growing = node(growing, vec![banner(), words(5), inside]);
        let around = node(around, vec![growing, banner()]);
        node(style(Display::Block), vec![around])
    };
    let wide = || [root(300., 400.), root(150., 400.), root(260., 500.)];
    let low = || {
        [
            root(150., 90.),
            Edit::Text(4, 9),
            root(180., 80.),
            root(200., 500.),
            root(200., 60.),
            root(120., 130.),
        ]
    };
    for basis in [LengthValue::Percent(0.), px(20.), px(200.)] {
        for height in [LengthValue::Auto, LengthValue::Percent(0.5)] {
            let edits: Vec<_> = wide().into_iter().chain(low()).collect();
            assert_fresh(page(basis, LengthValue::Auto, height), &edits);
        }
        let [measured, given] = [LengthValue::Auto, px(0.)].map(|minimum| {
            assert_fresh(page(basis, minimum, LengthValue::Auto), &wide())[0][1..].to_vec()
        });
        assert_eq!(measured, given, "{basis:?}");
    }
}

/// A button takes the width of its label, which the row then shrinks. An edit of the label
/// that keeps its size stops there, also once another button had the row laid out again.
#[test]
fn a_label_in_a_button_of_a_line_that_shrinks_keeps_an_edit() {
    let button = |words| {
        let button = BoxStyle {
            padding: [px(4.); 4],
            ..flex(FlexDirection::Column)
        };
        node(button, vec![text(style(Display::Block), words)])
    };
    let title = BoxStyle {
        flex_basis: px(0.),
        flex_grow: 1.,
        ..style(Display::Block)
    };
    let line = BoxStyle {
        align_items: AlignItems::Center,
        ..flex(FlexDirection::Row)
    };
    let line = node(line, vec![text(title, 1), button(1), button(1)]);
    let page = node(sized(px(130.), px(100.)), vec![line]);
    let work = |other| {
        let edits = [(4, other), (6, 1)].repeat(3);
        let edits: Vec<_> = (edits.into_iter())
            .map(|(label, words)| Edit::Text(label, words))
            .collect();
        assert_fresh(page.clone(), &edits)[0][6]
    };
    assert_eq!(work(2), work(1));
}

/// The outer row shrinks to the longest word of a label in a button. The label's record also
/// holds the width of that word, which is above the label's own minimum.
#[test]
fn a_row_follows_the_longest_word_of_a_label_in_a_button() {
    for height in [LengthValue::Auto, px(16.)] {
        let mut label = sized(LengthValue::Auto, height);
        label.min_size[0] = px(40.);
        let button = node(column(), vec![text(style(Display::None), 1)]);
        let grows = BoxStyle {
            flex_grow: 1.,
            ..flex(FlexDirection::Row)
        };
        let row = node(flex(FlexDirection::Row), vec![node(grows, vec![button])]);
        let [unbroken, broken] = UNBROKEN.map(|words| Edit::Text(4, words));
        let edits = [Edit::Style(4, label), unbroken, broken];
        assert_fresh(node(sized(px(105.), LengthValue::Auto), vec![row]), &edits);
    }
}

/// The inner column is as tall as its vertical item, 45px, and does not shrink below that.
#[test]
fn a_column_adds_up_the_heights_of_vertical_items() {
    let mut vertical = sized(px(45.), px(20.));
    vertical.writing.mode = WritingMode::VerticalRl;
    vertical.min_size[1] = px(0.);
    vertical.flex_grow = 1.;
    let growing = BoxStyle {
        flex_grow: 1.,
        ..column()
    };
    let held = BoxStyle {
        size: [LengthValue::Auto, px(60.)],
        ..column()
    };
    let half = sized(LengthValue::Auto, LengthValue::Percent(0.5));
    let growing = node(growing, vec![node(vertical, vec![])]);
    let root = block(vec![node(held, vec![node(half, vec![]), growing])]);
    let page = |width| Edit::Style(0, sized(px(width), LengthValue::Auto));
    assert_fresh(root, &[page(300.), page(200.)]);
}
