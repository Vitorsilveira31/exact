//! A box the cold path declines is answered by the general solver on its own, so the boxes
//! above it stay on the cold path (LLP 1186.007 E7).
use super::*;

fn plain(direction: FlexDirection) -> BoxStyle {
    BoxStyle {
        flex_direction: direction,
        size: [LengthValue::Auto; 2],
        min_size: [LengthValue::Px(0.); 2],
        ..container()
    }
}

/// Boxes inside each other, each beside an empty one. The cold path declines a level whose
/// flag is set: the level also holds lines packed in reverse.
fn nest(levels: impl Iterator<Item = (BoxStyle, bool)>) -> (SimpleTree, NodeKey) {
    let root_style = BoxStyle {
        size: [LengthValue::Px(300.), LengthValue::Px(400.)],
        ..container()
    };
    let (mut tree, root) = flat(root_style, &[]);
    let mut at = root;
    for (style, declines) in levels {
        at = tree.insert(Some(at), style);
        tree.insert(Some(at), item(20.));
        if declines {
            let reverse = BoxStyle {
                flex_wrap: FlexWrap::WrapReverse,
                ..plain(FlexDirection::Row)
            };
            let reverse = tree.insert(Some(at), reverse);
            tree.insert(Some(reverse), item(30.));
            tree.insert(Some(reverse), item(40.));
        }
    }
    (tree, root)
}

/// The charges and the general solver's steps in a whole first layout.
fn work((tree, root): (SimpleTree, NodeKey)) -> (u32, usize) {
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
    registry.flex = counted;
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry);
    job.begin_txn();
    let slices = LayoutCheckpoints::default();
    let roots = [(root, ConstraintSpace::default(), Solver::Flex)];
    let mut budget = Budget::new(u32::MAX);
    STEPS.with(|s| s.set(0));
    let mut task = job.txn_revalidate_roots(&roots, &slices);
    slices
        .run_to_completion(task.as_mut(), &mut budget)
        .unwrap();
    (u32::MAX - budget.remaining, STEPS.with(|s| s.get()))
}

fn check(build: impl Fn() -> (SimpleTree, NodeKey)) -> (u32, usize) {
    let (fast, reference, _) = solve(&build);
    assert_eq!(shapes(&fast), shapes(&reference));
    work(build())
}

#[test]
fn a_declined_box_leaves_the_boxes_above_it_on_the_fast_path() {
    let columns = |depth| {
        let (_, steps) =
            check(|| nest((1..=depth).map(|i| (plain(FlexDirection::Column), i == depth))));
        steps
    };
    assert_eq!(columns(4), columns(16));
}

/// A 300 px column around `outer`, each inside the one before it, and `boxes` in the last.
fn boxes_in(
    align_items: AlignItems,
    outer: &[BoxStyle],
    boxes: &[BoxStyle],
) -> (SimpleTree, NodeKey) {
    let root_style = BoxStyle {
        size: [LengthValue::Px(300.), LengthValue::Auto],
        align_items,
        ..plain(FlexDirection::Column)
    };
    let (mut tree, root) = flat(root_style, &[]);
    let mut at = root;
    for style in outer {
        at = tree.insert(Some(at), style.clone());
    }
    for style in boxes {
        tree.insert(Some(at), style.clone());
    }
    (tree, root)
}

fn rigid(direction: FlexDirection) -> BoxStyle {
    BoxStyle {
        flex_shrink: 0.,
        ..plain(direction)
    }
}

fn sized(size: [LengthValue; 2]) -> BoxStyle {
    BoxStyle {
        size,
        ..rigid(FlexDirection::Row)
    }
}

/// A column wrapped at its content height wraps again once a height is given.
#[test]
fn a_general_answer_at_a_content_height_is_not_reused_at_a_given_one() {
    let outer = [
        rigid(FlexDirection::Row),
        rigid(FlexDirection::Column),
        BoxStyle {
            flex_wrap: FlexWrap::Wrap,
            ..rigid(FlexDirection::Column)
        },
    ];
    let overlapping = BoxStyle {
        margin: [-3., 0., 0., 0.].map(LengthValue::Px),
        ..rigid(FlexDirection::Row)
    };
    let boxes = [
        sized([40., 16.].map(LengthValue::Px)),
        sized([120., 16.].map(LengthValue::Px)),
        overlapping,
    ];
    check(|| boxes_in(AlignItems::FlexEnd, &outer, &boxes));
}

/// A row's item sized by its content has no given width, so a column wrapping in it is not
/// answered on its own: the row takes the general solver's answer.
#[test]
fn a_declined_box_without_a_given_width_declines_the_boxes_up_to_one_with_it() {
    let outer = [
        rigid(FlexDirection::Row),
        BoxStyle {
            min_size: [LengthValue::Auto, LengthValue::Px(0.)],
            ..rigid(FlexDirection::Column)
        },
        BoxStyle {
            flex_wrap: FlexWrap::Wrap,
            flex_basis: LengthValue::Px(0.),
            ..rigid(FlexDirection::Column)
        },
    ];
    let boxes = [
        sized([40., 16.].map(LengthValue::Px)),
        sized([LengthValue::Px(200.), LengthValue::Auto]),
    ];
    check(|| boxes_in(AlignItems::Stretch, &outer, &boxes));
}

/// Around a box whose content height is not proved to stand, a row lays out its item at
/// that height and again with the height given. An answer that was not kept would double
/// the work at every row.
#[test]
fn boxes_inside_each_other_around_a_declined_one_do_not_multiply_the_work() {
    let filling = BoxStyle {
        flex_grow: 1.,
        flex_basis: LengthValue::Px(0.),
        ..plain(FlexDirection::Column)
    };
    let levels = [
        plain(FlexDirection::Row),
        filling,
        plain(FlexDirection::Column),
    ];
    let bottom = [
        BoxStyle {
            flex_wrap: FlexWrap::Wrap,
            ..rigid(FlexDirection::Column)
        },
        BoxStyle {
            flex_wrap: FlexWrap::WrapReverse,
            ..plain(FlexDirection::Row)
        },
    ];
    let cost = |depth| {
        let outer = levels.iter().cycle().take(depth).chain(&bottom);
        let outer: Vec<_> = outer.cloned().collect();
        let boxes = [40., 120.].map(|width| sized([width, 16.].map(LengthValue::Px)));
        check(|| boxes_in(AlignItems::Stretch, &outer, &boxes)).0
    };
    let (shallow, deep) = (cost(12), cost(24));
    assert!(
        deep <= 3 * shallow,
        "{shallow} charges at 12 levels, {deep} at 24"
    );
}

/// With no box declined, a box laid out again at a given height asks its item once more for
/// the content height it had.
#[test]
fn boxes_inside_each_other_laid_out_again_do_not_multiply_the_work() {
    let levels = [
        BoxStyle {
            flex_grow: 1.,
            flex_basis: LengthValue::Px(0.),
            ..plain(FlexDirection::Column)
        },
        plain(FlexDirection::Column),
        BoxStyle {
            flex_wrap: FlexWrap::Wrap,
            ..plain(FlexDirection::Row)
        },
    ];
    let boxes = [
        sized([LengthValue::Px(40.), LengthValue::Percent(1.)]),
        sized([40., 16.].map(LengthValue::Px)),
    ];
    let cost = |depth| {
        let outer: Vec<_> = levels.iter().cycle().take(depth).cloned().collect();
        let (charges, steps) = check(|| boxes_in(AlignItems::Stretch, &outer, &boxes));
        assert_eq!(steps, 0);
        charges
    };
    let (shallow, deep) = (cost(12), cost(24));
    assert!(
        deep <= 3 * shallow,
        "{shallow} charges at 12 levels, {deep} at 24"
    );
}
