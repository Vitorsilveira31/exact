//! Images that an edit gives a ratio, or takes it from, before they load. Such an image has no
//! content width, but with a ratio it fills the width it is given.
use super::images::{drawing, loaded, video, UNLOADED};
use super::*;

const AUTO: LengthValue = LengthValue::Auto;

fn image(style: BoxStyle, ratio: Option<AspectRatio>) -> BoxStyle {
    BoxStyle {
        aspect_ratio: ratio,
        leaf_sizing: LeafSizing::Replaced {
            ratio_from_host: ratio.is_none(),
        },
        ..style
    }
}

fn open(ratio: Option<AspectRatio>) -> BoxStyle {
    image(sized(AUTO, AUTO), ratio)
}

fn wide() -> Option<AspectRatio> {
    Some(AspectRatio::new(2., 1.))
}

fn start(direction: FlexDirection) -> BoxStyle {
    BoxStyle {
        align_items: AlignItems::FlexStart,
        ..flex(direction)
    }
}

/// `inside` in each of these boxes. The second item is the index of the innermost one.
fn around(inside: impl Fn() -> Vec<Node>) -> Vec<(Node, usize)> {
    let row = || start(FlexDirection::Row);
    let outer = [
        flex(FlexDirection::Row),
        column(),
        style(Display::Block),
        grid(Display::Grid, 1),
    ];
    let inner = [row(), column(), start(FlexDirection::Column), {
        grid(Display::Grid, 2)
    }];
    let mut trees = vec![(node(row(), inside()), 0), (block(inside()), 0)];
    for outer in outer {
        for inner in &inner {
            let inner = node(inner.clone(), inside());
            trees.push((block(vec![node(outer.clone(), vec![inner])]), 2));
        }
        for middle in [row(), start(FlexDirection::Column)] {
            let middle = node(middle, vec![node(row(), inside())]);
            trees.push((block(vec![node(outer.clone(), vec![middle])]), 3));
        }
    }
    trees
}

/// Every size, limit and alignment, with a ratio and without, given and taken back.
#[test]
fn an_edited_image_is_as_large_before_and_after_it_loads_as_in_a_fresh_layout() {
    let auto = [AUTO; 2];
    let limits = |min_size, max_size| BoxStyle {
        min_size,
        max_size,
        ..sized(AUTO, AUTO)
    };
    let aligned = |align_self| BoxStyle {
        align_self,
        ..sized(AUTO, AUTO)
    };
    let styles = [
        sized(AUTO, AUTO),
        sized(px(50.), AUTO),
        sized(LengthValue::Percent(0.5), AUTO),
        sized(AUTO, px(50.)),
        sized(px(50.), px(30.)),
        limits([px(30.), AUTO], auto),
        limits([AUTO, px(30.)], auto),
        limits(auto, [px(30.), AUTO]),
        limits(auto, [LengthValue::Percent(0.5), AUTO]),
        limits(auto, [AUTO, px(30.)]),
        aligned(AlignSelf::Stretch),
        aligned(AlignSelf::FlexStart),
        padded(4.),
    ];
    for style in &styles {
        for (tree, inner) in around(|| vec![Node(open(None), UNLOADED, vec![]), words(3)]) {
            let of = |ratio| Edit::Style(inner + 1, image(style.clone(), ratio));
            let taken = || Edit::Style(inner + 1, open(None));
            let edits = [
                of(wide()),
                taken(),
                of(None),
                Edit::Text(inner + 1, loaded(5, 4)),
                of(wide()),
                Edit::Text(inner + 1, UNLOADED),
            ];
            assert_fresh(tree, &edits);
        }
    }
}

fn words(n: i32) -> Node {
    text(style(Display::Block), n)
}

/// What else lets an image begin to fill its width.
#[test]
fn an_image_that_appears_with_a_ratio_or_gets_one_from_its_source_fills_its_width() {
    let given = image(sized(px(50.), px(30.)), wide());
    let firsts = [open(None), open(wide()), given.clone()];
    let beside = [words(3), node(sized(px(30.), AUTO), vec![])];
    for (first, beside) in firsts
        .iter()
        .flat_map(|s| beside.each_ref().map(|b| (s, b)))
    {
        for (tree, inner) in around(|| vec![Node(first.clone(), UNLOADED, vec![]), beside.clone()])
        {
            let (i, last) = (inner + 1, inner + 3);
            let to = |style: &BoxStyle| Edit::Style(i, style.clone());
            let added = [Edit::Add(inner, open(wide())), Edit::Text(last, UNLOADED)];
            let histories = [
                vec![
                    Edit::Text(i, drawing(4, 3)),
                    Edit::Text(i, UNLOADED),
                    Edit::Text(i, loaded(4, 3)),
                    Edit::Text(i, drawing(4, 3)),
                ],
                vec![to(&open(wide())), to(&given), to(&open(wide()))],
                vec![Edit::AtOnce(added.into()), Edit::Remove(last)],
                vec![Edit::Undone(vec![to(&open(wide()))]), to(&open(wide()))],
            ];
            for edits in histories {
                assert_fresh(tree.clone(), &edits);
            }
        }
    }
}

/// It can begin to fill its width, and stop again, while its content width stays as it is.
#[test]
fn an_image_that_is_shown_or_gets_another_source_changes_the_boxes_around_it() {
    let least = |ratio| {
        let mut image = open(ratio);
        image.min_size[0] = px(40.);
        image
    };
    let hidden = |style: &BoxStyle| BoxStyle {
        display: Display::None,
        ..style.clone()
    };
    let sources = [UNLOADED, loaded(5, 4), drawing(4, 3), video(4, 2)];
    let styles = [open(None), open(wide()), least(None), least(wide())];
    let beside = [words(3), node(sized(px(30.), AUTO), vec![])];
    for style in &styles {
        for (source, beside) in sources
            .iter()
            .flat_map(|&s| beside.each_ref().map(|b| (s, b)))
        {
            for (tree, inner) in
                around(|| vec![Node(hidden(style), source, vec![]), beside.clone()])
            {
                let i = inner + 1;
                let edits = [
                    Edit::Style(i, style.clone()),
                    Edit::Style(i, hidden(style)),
                    Edit::Style(i, style.clone()),
                    Edit::Text(i, drawing(4, 3)),
                    Edit::Text(i, loaded(4, 3)),
                    Edit::Text(i, video(4, 2)),
                    Edit::Text(i, drawing(4, 3)),
                    Edit::Text(i, UNLOADED),
                ];
                assert_fresh(tree, &edits);
            }
        }
    }
}

/// Its new source changes nothing outside its card, whatever stands beside that.
#[test]
fn an_image_of_given_width_that_gets_another_source_stays_in_the_box_around_it() {
    let charges = [2, 40].map(|beside| {
        let card = BoxStyle {
            size: [px(100.); 2],
            ..style(Display::Block)
        };
        let image = image(sized(px(50.), AUTO), None);
        let card = node(card, vec![Node(image, drawing(4, 3), vec![]), words(4)]);
        let mut items = vec![node(flex(FlexDirection::Row), vec![card])];
        items.extend((0..beside).map(|_| words(3)));
        let edits = [
            Edit::Text(3, drawing(5, 3)),
            Edit::Text(3, drawing(4, 3)),
            Edit::Text(3, drawing(5, 3)),
        ];
        assert_fresh(node(column(), items), &edits)
    });
    let [short, long] = charges.map(|ways| ways.map(|edits| edits[1..].to_vec()));
    assert_eq!(short, long);
}
