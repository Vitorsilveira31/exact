//! First layouts in which the fast path declines a box, and the passes that settle them.
use super::*;

fn column() -> BoxStyle {
    BoxStyle {
        display: Display::Flex,
        flex_direction: FlexDirection::Column,
        ..block()
    }
}

/// Columns in one another, each with ten boxes before the next. The fast path declines the row in
/// the last one. Returns the columns, the row and the box in it.
fn nested(depth: usize) -> (SimpleTree, Vec<NodeKey>, [NodeKey; 2]) {
    let mut tree = SimpleTree::default();
    let mut columns = Vec::new();
    for _ in 0..depth {
        columns.push(tree.insert(columns.last().copied(), column()));
        for _ in 0..10 {
            let row = tree.insert(columns.last().copied(), block());
            tree.insert(Some(row), sized(30., 10.));
        }
    }
    let declined = BoxStyle {
        display: Display::Flex,
        flex_wrap: FlexWrap::WrapReverse,
        ..block()
    };
    let row = tree.insert(columns.last().copied(), declined);
    let inside = tree.insert(Some(row), sized(40., 10.));
    (tree, columns, [row, inside])
}

/// The number of layouts made up to the one of the root.
fn made(job: &LayoutJob) -> u32 {
    let id = format!("{:?}", job.accepted_root().unwrap());
    id.trim_matches(|c: char| !c.is_ascii_digit())
        .parse()
        .unwrap()
}

/// The first layout found which boxes the fast path declines, so settling tries none of them, and
/// no box around them, before it lays them out in frames.
#[test]
fn a_root_settles_with_no_more_layouts_than_its_first() {
    for depth in [1, 4, 12] {
        let (tree, columns, [_, inside]) = nested(depth);
        let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
        turn(&mut job, columns[0], 200);
        let first = made(&job);
        job.settle();
        // One of them measures the row.
        assert_eq!(made(&job) - first, first + 1, "{depth}");
        assert_edit_holds(&mut job, columns[0], inside, 200);
    }
}

/// The box that the fast path declined is gone when the root settles: taken out later in the turn
/// of the first layout, or added by that turn, which was rolled back.
#[test]
fn a_root_settles_without_a_box_that_its_first_layout_declined() {
    for undone in [false, true] {
        let (tree, columns, [row, inside]) = nested(2);
        let style = tree.style(row).clone();
        let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
        let remove = |job: &mut LayoutSession| {
            for node in [inside, row] {
                job.txn_remove_begin(node);
                while !job.txn_remove_step() {}
            }
        };
        job.begin_txn();
        if undone {
            remove(&mut job);
            while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
            job.begin_txn();
            let row = job.txn_insert(columns.last().copied(), style);
            job.txn_insert(Some(row), sized(40., 10.));
        }
        revalidated_at(&mut job, columns[0], 200);
        if undone {
            while job.rollback_txn(&mut Budget::new(u32::MAX)).is_none() {}
            job.begin_txn();
        } else {
            remove(&mut job);
        }
        revalidated_at(&mut job, columns[0], 200);
        while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
        job.settle();
        let root = job.accepted_root().unwrap();
        assert_eq!(job.arena().get(root).size.height, px(200));
    }
}

/// A layout outside a turn leaves nothing to settle, so it notes no box. Settling asserts that.
#[test]
fn a_layout_outside_a_turn_notes_no_declined_box() {
    let (tree, columns, _) = nested(1);
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    job.start(columns[0], space(200), Solver::Block).unwrap();
    while !matches!(job.step(&mut Budget::new(u32::MAX)), Poll::Done(_)) {}
    let made_outside = made(&job);
    job.settle();
    assert_eq!(made(&job), made_outside);
}

/// While the declined row has no answer, the boxes around it go to frames, for the questions that a
/// try would have marked them for. After that they are tried again. In the first page that leaves an
/// answer without which an edit beside the block makes 6 layouts, not 5. In the second one a try
/// that comes too early costs the edit a layout more. In the third one the row is marked before it
/// is asked, and without a second try an edit makes 8 layouts.
#[test]
fn a_box_around_a_declined_one_is_tried_again_once_that_one_is_laid_out() {
    let row = || BoxStyle {
        display: Display::Flex,
        ..block()
    };
    let high = |s: BoxStyle, height| BoxStyle {
        min_size: [LengthValue::Auto, LengthValue::Px(height)],
        ..s
    };
    let reversed = BoxStyle {
        flex_wrap: FlexWrap::WrapReverse,
        ..row()
    };
    for (page, layouts) in [(1, 5), (2, 7), (3, 6)] {
        let mut tree = SimpleTree::default();
        let root = tree.insert(None, block());
        let (edited, around, last) = match page {
            1 => {
                let outer = tree.insert(Some(root), high(row(), 60.));
                let edited = tree.insert(Some(outer), sized(30., 10.));
                let around = tree.insert(Some(outer), high(block(), 60.));
                (edited, around, reversed.clone())
            }
            2 => {
                let given = BoxStyle {
                    size: [LengthValue::Auto, LengthValue::Px(80.)],
                    ..row()
                };
                let outer = tree.insert(Some(root), given);
                let inner = tree.insert(Some(outer), column());
                let edited = tree.insert(Some(inner), sized(30., 10.));
                let line = tree.insert(Some(inner), row());
                let around = tree.insert(Some(line), high(block(), 60.));
                tree.insert(Some(around), sized(30., 10.));
                (edited, around, high(reversed.clone(), 60.))
            }
            _ => {
                let outer = tree.insert(Some(root), column());
                let grows = BoxStyle {
                    flex_grow: 1.,
                    ..row()
                };
                let line = tree.insert(Some(outer), grows);
                let edited = tree.insert(Some(line), sized(30., 10.));
                let inner = tree.insert(Some(line), high(column(), 60.));
                let around = tree.insert(Some(inner), high(block(), 60.));
                tree.insert(Some(around), sized(30., 10.));
                (edited, around, reversed.clone())
            }
        };
        let declined = tree.insert(Some(around), last);
        tree.insert(Some(declined), sized(30., 10.));
        let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
        turn(&mut job, root, 200);
        job.settle();
        let before = made(&job);
        job.begin_txn();
        job.txn_set_style(edited, sized(40., 12.));
        revalidated_at(&mut job, root, 200);
        while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
        assert_eq!(made(&job) - before, layouts, "page {page}");
    }
}

/// The fast path declines both rows and the column in them, one inside the other. All three settle
/// in frames, so they record what the picture gives them, and an edit that leaves the picture's box
/// as it is asks nothing around it.
#[test]
fn boxes_that_decline_inside_one_another_settle_in_frames() {
    let row = |min_height| BoxStyle {
        display: Display::Flex,
        min_size: [LengthValue::Auto, min_height],
        ..block()
    };
    let mut fixed = column();
    fixed.size[1] = LengthValue::Px(36.);
    let mut picture = block();
    picture.size = [LengthValue::Px(36.), LengthValue::Percent(1.)];
    picture.leaf_sizing = LeafSizing::Replaced {
        ratio_from_host: true,
    };
    let rows = [row(LengthValue::Auto), row(LengthValue::Px(64.))];
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, block());
    let picture = [block()]
        .into_iter()
        .chain(rows)
        .chain([column(), fixed, picture])
        .fold(root, |parent, style| tree.insert(Some(parent), style));
    let source = |width| {
        let mut image = LeafMetrics::fixed([px(width), px(96)]);
        image.ratio = Some(f64::from(width) / 96.);
        Some(std::rc::Rc::new(image) as std::rc::Rc<dyn MeasureLeaf>)
    };
    let epoch = tree.epoch(picture);
    tree.set_measured_leaf(picture, epoch, source(96)).unwrap();
    let mut registry = registry();
    registry.register_measured_leaves();
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry);
    turn(&mut job, root, 400);
    job.settle();
    job.begin_txn();
    job.txn_set_leaf(picture, source(48));
    let edit = revalidated_at(&mut job, root, 400);
    assert_eq!(edit.child_questions, 0);
}
