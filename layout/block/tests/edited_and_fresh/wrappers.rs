//! Blocks of `height: 100%` around one child each, which the fast path lays out in one go.
use super::*;
use std::iter::once;

fn wrapper() -> BoxStyle {
    sized(LengthValue::Auto, LengthValue::Percent(1.))
}

/// Three wrappers in `outer`, around `page` and before a text, all in a row aligned at its
/// baselines. The wrappers are the boxes 2 to 4, the page is 5, and its first text 6.
fn wrapped(outer: BoxStyle, page: BoxStyle, inside: Vec<Node>) -> Node {
    let outer = BoxStyle {
        flex_grow: 1.,
        flex_basis: LengthValue::Percent(0.),
        ..outer
    };
    let innermost = node(wrapper(), vec![node(page, inside)]);
    let chain = node(wrapper(), vec![node(wrapper(), vec![innermost])]);
    let words = text(style(Display::Block), -1);
    node(aligned(300.), vec![node(outer, vec![chain]), words])
}

fn aligned(width: f32) -> BoxStyle {
    BoxStyle {
        size: [px(width), LengthValue::Auto],
        align_items: AlignItems::Baseline,
        ..flex(FlexDirection::Row)
    }
}

/// What makes a wrapper a box of its own, or puts it out of the flow.
fn changed() -> Vec<BoxStyle> {
    let with = |change: &dyn Fn(&mut BoxStyle)| {
        let mut style = wrapper();
        change(&mut style);
        style
    };
    vec![
        with(&|s| s.padding[0] = px(3.)),
        with(&|s| s.margin[0] = px(7.)),
        with(&|s| s.border.left = units(2)),
        with(&|s| s.overflow = [Overflow::Hidden; 2]),
        with(&|s| s.overflow = [Overflow::Auto; 2]),
        with(&|s| s.position = Position::Relative),
        with(&|s| s.size[0] = px(80.)),
        with(&|s| s.size[1] = LengthValue::Auto),
        with(&|s| s.max_size[1] = px(30.)),
        with(&|s| s.align_content = AlignContent::Center),
        with(&|s| s.display = Display::Flex),
        with(&|s| s.display = Display::None),
    ]
}

/// The turns of an edit of the second wrapper, and of a second child in it, between resizes.
fn edits() -> Vec<Edit> {
    let mut edits = vec![Edit::Style(0, aligned(200.)), Edit::Text(6, -5)];
    for (i, style) in changed().into_iter().enumerate() {
        let width = 140. + 20. * i as f32;
        edits.extend([
            Edit::Undone(vec![
                Edit::Style(3, style.clone()),
                Edit::Style(0, aligned(width + 5.)),
            ]),
            Edit::Style(3, style),
            Edit::Style(0, aligned(width)),
            Edit::Together(vec![
                Edit::Style(3, wrapper()),
                Edit::Style(0, aligned(width + 9.)),
            ]),
            Edit::Style(0, aligned(200.)),
            Edit::Text(6, -2 - (i as i32 % 3)),
        ]);
    }
    let second = sized(px(10.), px(6.));
    edits.extend([
        Edit::Add(3, second),
        Edit::Style(0, aligned(170.)),
        Edit::Text(6, -7),
        Edit::Style(0, aligned(200.)),
    ]);
    edits
}

fn assert_wrapped(outer: BoxStyle, page: BoxStyle, inside: Vec<Node>) {
    let tree = wrapped(outer, page, inside);
    let mut edits = edits();
    // The box that `edits` added comes after all others.
    edits.extend([Edit::Remove(count(&tree)), Edit::Style(0, aligned(230.))]);
    assert_fresh(tree, &edits);
}

fn count(node: &Node) -> usize {
    1 + node.2.iter().map(count).sum::<usize>()
}

fn words(n: i32) -> Node {
    text(style(Display::Block), n)
}

/// The page is taller than the wrappers, which pass its overflow and baselines on, or is as high
/// as they are, moved by margins or an inset, or no box that takes part in the flow.
#[test]
fn a_page_in_wrappers_is_laid_out_as_in_boxes_of_their_own() {
    let given = || sized(LengthValue::Auto, px(60.));
    let block = || style(Display::Block);
    let with = |change: &dyn Fn(&mut BoxStyle)| {
        let mut style = block();
        change(&mut style);
        style
    };
    let pages = [
        block(),
        wrapper(),
        flex(FlexDirection::Column),
        flex(FlexDirection::Row),
        with(&|s| s.margin = [px(9.), px(4.), px(5.), LengthValue::Auto]),
        with(&|s| {
            s.margin = [px(-6.), LengthValue::Auto, px(0.), LengthValue::Auto];
            s.size[0] = px(50.);
        }),
        with(&|s| s.overflow = [Overflow::Hidden; 2]),
        with(&|s| s.position = Position::Relative),
        with(&|s| {
            s.position = Position::Relative;
            s.inset[0] = px(3.);
        }),
        with(&|s| s.position = Position::Absolute),
        with(&|s| s.size[1] = LengthValue::Keyword(SizeKeyword::Stretch)),
    ];
    for page in pages {
        assert_wrapped(given(), page, vec![words(-3), words(2)]);
    }
}

/// The margins of what is in the page collapse through it and the wrappers at the top, and stay
/// inside at the bottom. An absolute box in the page takes its size from a box further out.
#[test]
fn margins_and_absolute_boxes_pass_through_wrappers() {
    let block = || style(Display::Block);
    let given = || sized(LengthValue::Auto, px(60.));
    let margins = BoxStyle {
        margin: [px(8.), px(0.), px(11.), px(0.)],
        ..block()
    };
    let absolute = BoxStyle {
        position: Position::Absolute,
        ..sized(LengthValue::Percent(0.5), LengthValue::Percent(1.))
    };
    let first = || text(margins.clone(), -3);
    assert_wrapped(given(), block(), vec![first(), words(1)]);
    assert_wrapped(
        given(),
        block(),
        vec![words(-1), node(margins.clone(), vec![])],
    );
    assert_wrapped(
        given(),
        block(),
        vec![words(-1), node(absolute.clone(), vec![])],
    );
    let positioned = BoxStyle {
        position: Position::Relative,
        ..given()
    };
    assert_wrapped(positioned, block(), vec![words(-1), node(absolute, vec![])]);
}

/// Around the wrappers is a box without a height, one of height 0, a scroll container or an upright one.
#[test]
fn wrappers_take_the_height_of_any_box() {
    let given = |height| sized(LengthValue::Auto, height);
    let mut port = given(px(40.));
    port.overflow = [Overflow::Auto; 2];
    let mut upright = given(px(80.));
    upright.writing.mode = WritingMode::VerticalRl;
    for outer in [given(LengthValue::Auto), given(px(0.)), port, upright] {
        assert_wrapped(outer, style(Display::Block), vec![words(-3), words(2)]);
    }
}

/// A box of a given height holds an edit in it. The kept answers of the wrappers for other widths,
/// which a grid asks for, are old from then on, also once they were laid out again.
#[test]
fn an_edit_held_in_wrappers_shows_at_every_width() {
    let within = |count, inside| {
        (0..count).fold(inside, |inside, _| {
            node(style(Display::Block), vec![inside])
        })
    };
    let mut lanes = style(Display::Grid);
    lanes.grid.columns = vec![GridTrackSize::Fr(1.), GridTrackSize::Length(px(30.))].into();
    let mut narrow = flex(FlexDirection::Row);
    narrow.size[0] = px(145.);
    let mut clip = wrapper();
    clip.overflow = [Overflow::Clip; 2];
    // The last page has more boxes than are looked through to renew an answer.
    for (above, holder, beside) in [
        (0, LengthValue::Auto, 0),
        (2, px(80.), 0),
        (0, px(80.), 2100),
    ] {
        let empty = (0..beside).map(|_| node(style(Display::Block), vec![]));
        let inner = node(sized(LengthValue::Auto, holder), vec![words(-3)]);
        let page = node(style(Display::Block), once(inner).chain(empty).collect());
        let chain = (0..4).fold(page, |page, _| node(wrapper(), vec![page]));
        let held = within(above, node(sized(LengthValue::Auto, px(90.)), vec![chain]));
        let column = node(style(Display::Block), vec![held, within(5, words(-5))]);
        let tree = node(lanes.clone(), vec![column, words(1)]);
        let edits = [
            Edit::Style(0, narrow.clone()),
            Edit::Text(above + 10, -5),
            Edit::Style(above + 4, clip.clone()),
            Edit::Style(0, flex(FlexDirection::Row)),
        ];
        assert_fresh(node(flex(FlexDirection::Row), vec![tree]), &edits);
    }
}
