//! Random screens of an app: columns of the window's height, each with a line above and one below an
//! item that takes the rest, which holds the next column or a list. Texts everywhere change their
//! heights, with and without a resize before.
use super::random::Random;
use super::*;

const WORDS: [i32; 6] = [1, 2, 9, 20, 60, 150];

fn window(random: &mut Random) -> BoxStyle {
    let width = random.of(&[160., 200., 300.]);
    BoxStyle {
        size: [px(width), px(random.of(&[60., 200., 400., 900.]))],
        ..flex(FlexDirection::Column)
    }
}

/// The item that takes the rest of a column. Its basis, its minimum and what it does with content that
/// is too tall decide whether the column reads the height of that.
fn rest(random: &mut Random, display: Display) -> BoxStyle {
    use LengthValue::{Auto, Percent};
    let mut s = flex(FlexDirection::Column);
    s.display = display;
    s.flex_grow = random.of(&[1., 1., 1., 2.]);
    s.flex_shrink = random.of(&[1., 1., 0.]);
    s.flex_basis = random.of(&[
        Percent(0.),
        Percent(0.),
        Percent(0.5),
        px(0.),
        px(24.),
        Auto,
    ]);
    s.min_size[1] = random.of(&[Auto, Auto, px(0.), px(40.)]);
    if random.percent(25) {
        s.overflow = [Overflow::Hidden; 2];
    }
    if random.percent(15) {
        s.margin[0] = px(random.of(&[6., -10.]));
    }
    if random.percent(10) {
        s.size[1] = random.of(&[px(50.), Percent(0.5)]);
    }
    if random.percent(10) {
        s.gap[1] = px(5.);
    }
    s
}

fn line(random: &mut Random) -> Node {
    let words = random.of(&WORDS[..3]);
    let label = text(style(Display::Block), words);
    match random.below(3) {
        0 => label,
        1 => node(
            flex(FlexDirection::Row),
            vec![label, text(style(Display::Block), 1)],
        ),
        _ => node(padded(4.), vec![label]),
    }
}

/// A line, the item that takes the rest, seldom two of them, and mostly a line.
fn column(random: &mut Random, levels: usize) -> Vec<Node> {
    let mut items = vec![line(random)];
    for _ in 0..random.of(&[1, 1, 1, 2]) {
        let display = match levels {
            0 => random.of(&[Display::Block, Display::Flex]),
            _ => Display::Flex,
        };
        let mut s = rest(random, display);
        let inside = if levels == 0 {
            (0..random.below(4)).map(|_| line(random)).collect()
        } else if random.percent(25) {
            // A bar beside the page.
            s.flex_direction = FlexDirection::Row;
            let mut wide = rest(random, Display::Flex);
            wide.min_size = [px(0.), LengthValue::Auto];
            let page = node(wide, column(random, levels - 1));
            let mut bar = flex(FlexDirection::Column);
            bar.size[0] = px(60.);
            let bar = node(bar, column(random, 0));
            vec![bar, page]
        } else {
            column(random, levels - 1)
        };
        let words = random.of(&WORDS);
        items.push(if levels == 0 && random.percent(25) {
            text(s, words)
        } else {
            node(s, inside)
        });
    }
    if random.percent(70) {
        items.push(line(random));
    }
    items
}

#[test]
fn texts_in_the_screens_of_an_app_change_their_heights() {
    for seed in 0..PAGES {
        let mut random = Random::new(seed);
        let levels = random.below(4);
        let page = node(window(&mut random), column(&mut random, levels));
        let mut texts = vec![];
        fn note(node: &Node, at: &mut usize, texts: &mut Vec<usize>) {
            if node.1 != 0 {
                texts.push(*at);
            }
            *at += 1;
            node.2.iter().for_each(|child| note(child, at, texts));
        }
        note(&page, &mut 0, &mut texts);
        let edit = |random: &mut Random| Edit::Text(random.of(&texts), random.of(&WORDS));
        let edits: Vec<_> = (0..8)
            .map(|_| match random.below(10) {
                0..=3 => Edit::Style(0, window(&mut random)),
                4 => Edit::Undone(vec![edit(&mut random), edit(&mut random)]),
                5 => Edit::AtOnce(vec![edit(&mut random), edit(&mut random)]),
                _ => edit(&mut random),
            })
            .collect();
        let fresh = std::panic::AssertUnwindSafe(|| assert_fresh(page, &edits));
        assert!(std::panic::catch_unwind(fresh).is_ok(), "page {seed}");
    }
}

const PAGES: u64 = 200;

/// The window reads the height of the list to share out what is left. An edit in a row that keeps its
/// height ends in the row all the same, also right after a resize.
#[test]
fn an_edit_in_a_growing_list_ends_in_its_row() {
    let window = |width| BoxStyle {
        size: [px(width), px(2000.)],
        ..flex(FlexDirection::Column)
    };
    let mut list = flex(FlexDirection::Column);
    list.flex_grow = 1.;
    let mut fixed = style(Display::Block);
    fixed.size[1] = px(40.);
    let words = |n| text(style(Display::Block), n);
    let rows = (0..40).map(|_| node(fixed.clone(), vec![block(vec![words(2)])]));
    let page = node(
        window(300.),
        vec![words(2), node(list, rows.collect()), words(1)],
    );
    let edits = [
        Edit::Style(0, window(200.)),
        Edit::Text(5, 1),
        Edit::Text(8, 1),
    ];
    let [work, _] = assert_fresh(page, &edits);
    assert!(work[2] < 10 && work[3] < 10, "{work:?}");
}

/// Only where the content of the window is measured has the innermost column no height of its own.
/// There its basis of `0%` is its content, which its layouts in the window do not show.
#[test]
fn a_text_that_outgrows_a_basis_in_per_cent_moves_the_box_below_the_columns() {
    let window = |width, height| BoxStyle {
        size: [px(width), px(height)],
        ..flex(FlexDirection::Column)
    };
    let column = |basis, overflow| BoxStyle {
        flex_grow: 1.,
        flex_basis: basis,
        overflow: [overflow; 2],
        ..flex(FlexDirection::Column)
    };
    let words = |n| text(style(Display::Block), n);
    let mut empty = style(Display::Block);
    empty.flex_grow = 1.;
    let content = vec![words(150), node(empty, vec![]), words(2)];
    let inner = node(column(LengthValue::Percent(0.), Overflow::Hidden), content);
    let middle = node(column(px(24.), Overflow::Visible), vec![inner]);
    let outer = node(column(px(24.), Overflow::Hidden), vec![middle]);
    let page = node(window(300., 900.), vec![outer, words(1)]);
    let edits = [
        Edit::Style(0, window(200., 60.)),
        Edit::Text(7, 2),
        Edit::Style(0, window(200., 900.)),
        Edit::Text(6, 150),
    ];
    assert_fresh(page, &edits);
}

/// A grid measures a column of a given height, which lays its growing item out at the height left.
#[test]
fn a_column_that_is_only_measured_has_a_growing_item() {
    let mut column = flex(FlexDirection::Column);
    column.size[1] = px(400.);
    let mut grows = flex(FlexDirection::Column);
    grows.flex_grow = 1.;
    let words = |n| text(style(Display::Block), n);
    let first = block(vec![block(vec![words(2)])]);
    let page = node(
        style(Display::Grid),
        vec![node(
            column,
            vec![first, block(vec![block(vec![words(3)])])],
        )],
    );
    let narrow = Edit::Style(0, sized(px(200.), LengthValue::Auto));
    for edits in [
        vec![Edit::Style(2, grows.clone())],
        vec![
            narrow,
            Edit::Style(2, grows.clone()),
            Edit::Text(4, 9),
            Edit::Text(7, 30),
        ],
        vec![
            Edit::Style(2, grows.clone()),
            Edit::Text(4, 9),
            Edit::Text(7, 30),
            Edit::Text(4, 60),
        ],
    ] {
        assert_fresh(page.clone(), &edits);
    }
}

/// A column as wide as its window reads the smallest width of a centred item only once the window is
/// narrower than the item's widest line. Both times the item can be as wide as its longest word.
#[test]
fn a_centred_item_that_grows_follows_its_longest_word_after_a_resize() {
    let [long, short, less] = super::wrapping_columns::ONE_WORD;
    let window = |width| BoxStyle {
        size: [px(width), px(400.)],
        align_items: AlignItems::Center,
        ..flex(FlexDirection::Column)
    };
    let mut grows = flex(FlexDirection::Column);
    grows.flex_grow = 1.;
    let (narrow, narrower) = (Edit::Style(0, window(130.)), Edit::Style(0, window(120.)));
    let word = |word| Edit::Text(3, word);
    for inner in [style(Display::Block), flex(FlexDirection::Column)] {
        let texts = [long, 4].map(|words| text(style(Display::Block), words));
        let page = node(
            window(300.),
            vec![node(grows.clone(), vec![node(inner, texts.to_vec())])],
        );
        for edits in [
            vec![narrow.clone(), word(short)],
            vec![word(less), word(long), narrow.clone(), word(short)],
            vec![narrow.clone(), narrower.clone(), word(less), word(short)],
        ] {
            assert_fresh(page.clone(), &edits);
        }
    }
}
