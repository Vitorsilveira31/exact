//! A box in a row whose height another item gives, so that it is laid out at the height of its
//! content and again at the row's. An edit of what decides where its items stand is followed.
use super::heights_in_grids::with;
use super::*;

/// In a page of 300px, `container` in a row beside a text, whose lines give the row its height.
fn beside_a_text(container: Node) -> Node {
    let row = node(
        flex(FlexDirection::Row),
        vec![container, text(style(Display::Block), 30)],
    );
    node(sized(px(300.), LengthValue::Auto), vec![row])
}

const CONTAINER: usize = 2;
/// Its items: a text, a block around a text, and an empty box.
const ITEMS: [usize; 3] = [3, 4, 6];
const TEXT_INSIDE: usize = 5;
const TEXT_BESIDE: usize = 7;

fn item_styles() -> [BoxStyle; 3] {
    let rigid = |s| with(s, |s| s.flex_shrink = 0.);
    [
        rigid(style(Display::Block)),
        rigid(style(Display::Block)),
        rigid(sized(px(20.), px(10.))),
    ]
}

fn holding(container: BoxStyle, items: [BoxStyle; 3]) -> Node {
    let [first, second, third] = items;
    let plain = style(Display::Block);
    let items = vec![
        text(first, 2),
        node(second, vec![text(plain, 1)]),
        node(third, vec![]),
    ];
    beside_a_text(node(container, items))
}

/// Edits the box at `index` between the styles `before` and `after`, and before and after a resize
/// also the texts, so that both the height of the content and the one that is given change.
fn assert_followed(page: impl Fn() -> Node, index: usize, before: &BoxStyle, after: &BoxStyle) {
    let becomes = |s: &BoxStyle| Edit::Style(index, s.clone());
    let width = |width| Edit::Style(0, sized(px(width), LengthValue::Auto));
    assert_fresh(
        page(),
        &[
            becomes(after),
            Edit::Text(TEXT_INSIDE, 4),
            Edit::Text(TEXT_BESIDE, 40),
            becomes(before),
            width(260.),
            becomes(after),
            Edit::Text(TEXT_BESIDE, 20),
            width(280.),
            Edit::Text(TEXT_INSIDE, 1),
            becomes(before),
        ],
    );
}

const DIRECTIONS: [FlexDirection; 4] = [
    FlexDirection::Row,
    FlexDirection::RowReverse,
    FlexDirection::Column,
    FlexDirection::ColumnReverse,
];

/// Changes the container's style by each of `edits`, in each direction.
fn assert_container_followed(edits: &[&dyn Fn(&mut BoxStyle)]) {
    for direction in DIRECTIONS {
        let starts = with(flex(direction), |s| s.align_items = AlignItems::Start);
        for edit in edits {
            let page = || holding(starts.clone(), item_styles());
            let after = with(starts.clone(), edit);
            assert_followed(page, CONTAINER, &starts, &after);
        }
    }
}

/// Changes the style of each item by each of `edits`, in each direction.
fn assert_items_followed(edits: &[&dyn Fn(&mut BoxStyle)]) {
    for direction in DIRECTIONS {
        let starts = with(flex(direction), |s| s.align_items = AlignItems::Start);
        for (index, before) in ITEMS.into_iter().zip(item_styles()) {
            for edit in edits {
                let page = || holding(starts.clone(), item_styles());
                assert_followed(page, index, &before, &with(before.clone(), edit));
            }
        }
    }
}

#[test]
fn an_edit_of_justify_content_moves_the_items_of_a_box_with_a_given_height() {
    use JustifyContent::*;
    let values = [
        End,
        FlexEnd,
        Center,
        SpaceBetween,
        SpaceAround,
        SpaceEvenly,
        SafeCenter,
        SafeEnd,
    ];
    for value in values {
        assert_container_followed(&[&|s| s.justify_content = value]);
    }
}

#[test]
fn an_edit_of_align_items_moves_the_items_of_a_box_with_a_given_height() {
    use AlignItems::*;
    let values = [
        Normal, Stretch, End, FlexEnd, Center, Baseline, SafeCenter, SafeEnd,
    ];
    for value in values {
        assert_container_followed(&[&|s| s.align_items = value]);
    }
}

#[test]
fn an_edit_of_align_self_moves_an_item_of_a_box_with_a_given_height() {
    use AlignSelf::*;
    for value in [Stretch, End, FlexEnd, Center, Baseline, SafeCenter] {
        assert_items_followed(&[&|s| s.align_self = value]);
    }
}

#[test]
fn an_edit_of_an_automatic_margin_moves_an_item_of_a_box_with_a_given_height() {
    let auto = LengthValue::Auto;
    assert_items_followed(&[
        &|s| s.margin[0] = auto,
        &|s| s.margin[2] = auto,
        &|s| [s.margin[0], s.margin[2]] = [auto; 2],
        &|s| s.margin[0] = px(7.),
        &|s| s.margin[2] = px(-30.),
    ]);
}

#[test]
fn an_edit_of_a_gap_moves_the_items_of_a_box_with_a_given_height() {
    let centered = |s: &mut BoxStyle, gap| {
        s.justify_content = JustifyContent::Center;
        s.gap = [gap; 2];
    };
    assert_container_followed(&[&|s| s.gap = [px(6.); 2], &|s| centered(s, px(6.)), &|s| {
        centered(s, LengthValue::Percent(0.1))
    }]);
}

#[test]
fn an_edit_of_order_moves_the_items_of_a_box_with_a_given_height() {
    assert_items_followed(&[&|s| s.order = 1, &|s| s.order = -1]);
}

#[test]
fn an_edit_of_a_direction_moves_the_items_of_a_box_with_a_given_height() {
    for before in DIRECTIONS {
        for after in DIRECTIONS {
            for justify in [JustifyContent::Normal, JustifyContent::Center] {
                let in_direction = |direction| {
                    with(flex(direction), |s| {
                        s.align_items = AlignItems::Start;
                        s.justify_content = justify;
                    })
                };
                let [before, after] = [before, after].map(in_direction);
                let page = || holding(before.clone(), item_styles());
                assert_followed(page, CONTAINER, &before, &after);
            }
        }
    }
}

/// An item that takes the room of a column or gives way to it gets another size.
#[test]
fn an_edit_lets_an_item_grow_or_shrink_in_a_box_with_a_given_height() {
    assert_items_followed(&[
        &|s| s.flex_grow = 1.,
        &|s| s.flex_shrink = 1.,
        &|s| (s.flex_basis, s.flex_grow) = (LengthValue::Percent(0.), 1.),
        &|s| (s.flex_basis, s.flex_shrink) = (px(90.), 1.),
        &|s| s.min_size[1] = px(200.),
        &|s| s.size[1] = LengthValue::Percent(0.5),
        &|s| (s.position, s.inset[0]) = (Position::Relative, px(3.)),
        &|s| (s.position, s.inset[0]) = (Position::Relative, LengthValue::Percent(0.1)),
        &|s| (s.position, s.inset[2]) = (Position::Absolute, px(3.)),
        &|s| s.display = Display::None,
    ]);
}

#[test]
fn an_edit_of_a_block_with_a_given_height_is_followed() {
    let before = style(Display::Block);
    let edits: [&dyn Fn(&mut BoxStyle); 6] = [
        &|s| s.padding = [px(5.); 4],
        &|s| s.min_size[1] = px(100.),
        &|s| s.max_size[1] = px(30.),
        &|s| s.align_self = AlignSelf::Center,
        &|s| s.overflow = [Overflow::Hidden; 2],
        &|s| s.position = Position::Relative,
    ];
    for edit in edits {
        let page = || holding(before.clone(), item_styles());
        assert_followed(page, CONTAINER, &before, &with(before.clone(), edit));
    }
}
