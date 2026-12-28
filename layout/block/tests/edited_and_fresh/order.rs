//! Edits of flex containers whose items have an `order`.
use super::*;

fn ordered(order: i32, s: &BoxStyle) -> BoxStyle {
    BoxStyle { order, ..s.clone() }
}

/// Rows and columns, some of which wrap, are aligned, or shrink around their items.
fn containers() -> Vec<BoxStyle> {
    use FlexDirection::{Column, ColumnReverse, Row};
    let plain = |flex_direction| BoxStyle {
        flex_direction,
        position: Position::Relative,
        ..style(Display::Flex)
    };
    let wraps = |flex_direction| BoxStyle {
        flex_wrap: FlexWrap::Wrap,
        ..plain(flex_direction)
    };
    let fits = BoxStyle {
        size: [
            LengthValue::Keyword(SizeKeyword::FitContent),
            LengthValue::Auto,
        ],
        align_items: AlignItems::Baseline,
        ..plain(Row)
    };
    vec![
        plain(Row),
        wraps(Row),
        fits,
        plain(Column),
        plain(ColumnReverse),
        BoxStyle {
            size: [LengthValue::Auto, px(90.)],
            ..wraps(Column)
        },
    ]
}

/// A page around a container of `count` items, each around a text, some with an `order`. Item `n` is
/// box `2 * n + 2`, and its text the next one.
fn page(container: &BoxStyle, item: &BoxStyle, count: usize, orders: &[(usize, i32)]) -> Node {
    let items = (0..count).map(|n| {
        let order = orders.iter().find(|(at, _)| *at == n).map_or(0, |o| o.1);
        let words = 1 + (n % 3) as i32;
        let words = if n % 2 == 0 { words } else { -words };
        node(
            ordered(order, item),
            vec![text(style(Display::Block), words)],
        )
    });
    node(
        style(Display::Block),
        vec![node(container.clone(), items.collect())],
    )
}

/// The first item with an `order` comes, others change theirs, and the last one goes, by its style
/// and with its box. Texts and the page's width change between.
#[test]
fn an_order_comes_and_goes() {
    let absolute = BoxStyle {
        position: Position::Absolute,
        inset: [px(2.), LengthValue::Auto, LengthValue::Auto, px(3.)],
        ..style(Display::Block)
    };
    let at = |n| 2 * n + 2;
    for container in containers() {
        for item in [
            padded(1.),
            BoxStyle {
                flex_grow: 1.,
                ..padded(0.)
            },
        ] {
            // The longer list is one that an edit patches.
            for count in [4, 18] {
                let give = |n, order| Edit::Style(at(n), ordered(order, &item));
                let words = |n, words| Edit::Text(at(n) + 1, words);
                let wide = |width| Edit::Style(0, sized(px(width), LengthValue::Auto));
                let added = at(count);
                let edits = [
                    words(1, 5),
                    give(2, -1),
                    words(2, 4),
                    words(1, 2),
                    wide(200.),
                    give(2, 1),
                    give(0, 1),
                    words(0, 3),
                    Edit::Undone(vec![give(0, -2), words(0, 1)]),
                    Edit::Together(vec![give(0, 0), words(3, 4), give(3, 2)]),
                    Edit::AtOnce(vec![give(3, 0), give(1, 3)]),
                    give(1, 0),
                    wide(290.),
                    // The last one: no item moves now.
                    give(2, 0),
                    words(2, 1),
                    Edit::Add(1, ordered(-1, &item)),
                    words(3, 1),
                    Edit::Move(at(1), 1, 0),
                    Edit::Style(added, ordered(-1, &absolute)),
                    Edit::Style(added, ordered(-2, &item)),
                    Edit::Remove(added),
                    words(1, 6),
                ];
                assert_fresh(page(&container, &item, count, &[]), &edits);
            }
        }
    }
}

/// Items whose `order` is that of the document, and items that it moves, in lists that are long
/// enough to be patched.
#[test]
fn a_text_changes_among_items_with_an_order() {
    let item = padded(1.);
    for container in containers() {
        for orders in [
            &[(0, -1)][..],
            &[(17, 1)],
            &[(17, -1)],
            &[(0, 1)],
            &[(3, 1), (9, -1), (12, 1)],
        ] {
            let words = |n: usize, words| Edit::Text(2 * n + 3, words);
            let edits = [
                words(0, 6),
                words(17, 5),
                words(9, 3),
                words(3, 2),
                Edit::Together(vec![words(4, 1), words(17, 1)]),
                Edit::Undone(vec![words(3, 7)]),
                words(12, 4),
            ];
            assert_fresh(page(&container, &item, 18, orders), &edits);
        }
    }
}

/// The page beside a sidebar that stands before it is laid out by the fast path: a resize costs what
/// it does where the document has the sidebar first.
#[test]
fn a_resize_beside_a_sidebar_with_an_order_costs_no_more() {
    let sidebar = |order| {
        let rows = (0..6).map(|n| text(style(Display::Block), 1 + n % 2));
        let s = BoxStyle {
            order,
            flex_direction: FlexDirection::Column,
            flex_shrink: 0.,
            size: [px(90.), LengthValue::Auto],
            ..style(Display::Flex)
        };
        node(s, rows.collect())
    };
    let content = || {
        let rows = (0..9).map(|n| text(style(Display::Block), 3 + n));
        let s = BoxStyle {
            flex_direction: FlexDirection::Column,
            flex_grow: 1.,
            flex_basis: px(0.),
            ..style(Display::Flex)
        };
        node(s, rows.collect())
    };
    let work = |items| {
        let around = |s, inside| node(s, vec![inside]);
        let row = node(style(Display::Flex), items);
        let root = around(style(Display::Block), around(style(Display::Block), row));
        let wide = |width| Edit::Style(0, sized(px(width), LengthValue::Auto));
        let [work, _] = assert_fresh(root, &[wide(300.), wide(250.), wide(280.)]);
        work
    };
    assert_eq!(
        work(vec![content(), sidebar(-1)]),
        work(vec![sidebar(0), content()])
    );
}
