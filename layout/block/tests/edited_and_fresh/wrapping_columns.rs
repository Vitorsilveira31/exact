//! A wrapping column breaks its line at a height once that is given, and gets wider.
use super::*;

/// A column with a height, which gives each item its own.
fn root(items: Vec<Node>) -> Node {
    let given = BoxStyle {
        size: [px(320.), px(400.)],
        ..column()
    };
    node(given, items)
}

fn row() -> BoxStyle {
    BoxStyle {
        flex_shrink: 0.,
        ..style(Display::Flex)
    }
}

fn limited(s: BoxStyle) -> BoxStyle {
    BoxStyle {
        max_size: [LengthValue::Auto, px(25.)],
        ..s
    }
}

fn wrapping(items: Vec<Node>) -> Node {
    let wraps = BoxStyle {
        flex_wrap: FlexWrap::Wrap,
        flex_shrink: 0.,
        min_size: [LengthValue::Auto, px(0.)],
        ..column()
    };
    node(wraps, items)
}

fn rigid(width: f32, height: f32) -> Node {
    let s = BoxStyle {
        flex_shrink: 0.,
        ..sized(px(width), px(height))
    };
    node(s, vec![])
}

/// The column is 26 high, and breaks once the 25 of the box around it are given.
#[test]
fn a_limit_that_becomes_a_height_breaks_the_line() {
    let around = BoxStyle {
        size: [px(90.), LengthValue::Auto],
        ..limited(row())
    };
    let items = vec![text(style(Display::Block), 2), rigid(200., 10.)];
    let centered = BoxStyle {
        align_items: AlignItems::Center,
        ..row()
    };
    let given = BoxStyle {
        size: [LengthValue::Auto, px(60.)],
        ..column()
    };
    assert_fresh(
        node(centered, vec![node(around, vec![wrapping(items)])]),
        &[Edit::Style(0, given)],
    );
}

/// The edited row keeps its size, and the one around it gives it that as a height all the
/// same. In Chromium the edited row is then 80 wide, for columns of 40 and 20 and a sibling.
#[test]
fn a_row_of_the_same_size_is_asked_for_the_height_it_is_given() {
    let given = BoxStyle {
        size: [LengthValue::Auto, px(60.)],
        ..row()
    };
    let inside = vec![
        wrapping(vec![rigid(40., 16.), rigid(20., 20.)]),
        rigid(20., 20.),
    ];
    let tall = rigid(20., 70.);
    assert_fresh(
        root(vec![node(row(), vec![node(given, inside), tall])]),
        &[Edit::Style(2, limited(row()))],
    );
}

/// The width of a grid in a row follows the height that the row gives it: 60 in Chromium.
#[test]
fn a_grid_around_a_wrapping_column_reads_its_height() {
    let grid = BoxStyle {
        flex_shrink: 0.,
        ..style(Display::Grid)
    };
    let around = node(grid, vec![wrapping(vec![rigid(40., 16.), rigid(20., 20.)])]);
    assert_fresh(
        root(vec![node(row(), vec![around])]),
        &[Edit::Style(1, limited(row()))],
    );
}

/// A search that finds no wrapping column keeps that for every box below, until a turn brings one
/// there or, undone, brings one back.
#[test]
fn a_wrapping_column_is_looked_for_again_in_a_turn_and_after_it_is_undone() {
    type Job = LayoutJob<SimpleTree>;
    let wraps = BoxStyle {
        flex_wrap: FlexWrap::Wrap,
        ..column()
    };
    let picture = BoxStyle {
        aspect_ratio: Some(AspectRatio::new(1., 1.)),
        ..style(Display::Block)
    };
    let mut tree = SimpleTree::default();
    let root = tree.insert(None, style(Display::Block));
    let [outer, aside] = [(); 2].map(|_| tree.insert(Some(root), style(Display::Block)));
    let card = tree.insert(Some(outer), style(Display::Block));
    let first = tree.insert(Some(card), picture.clone());
    let wrapping = tree.insert(Some(aside), wraps.clone());
    let registry = SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry);
    // The search from the outer box looks into the card.
    let holds =
        |job: &Job| [outer, card].map(|node| holds_wrapping_column(job.tree(), job.arena(), node));
    let undone = |job: &mut Job, change: &dyn Fn(&mut Job), before: bool| {
        assert_eq!(holds(job), [before; 2]);
        job.begin_txn();
        change(job);
        assert_eq!(holds(job), [!before; 2]);
        while job.rollback_txn(&mut Budget::new(u32::MAX)).is_none() {}
        assert_eq!(holds(job), [before; 2]);
    };
    undone(
        &mut job,
        &|job| job.txn_set_style(first, wraps.clone()),
        false,
    );
    undone(&mut job, &|job| job.txn_reparent(wrapping, card, 0), false);
    let add = |job: &mut Job| {
        job.txn_insert(Some(card), wraps.clone());
    };
    undone(&mut job, &add, false);
    job.begin_txn();
    job.txn_reparent(wrapping, card, 0);
    while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
    let to_picture = |job: &mut Job| job.txn_set_style(wrapping, picture.clone());
    undone(&mut job, &to_picture, true);
    undone(&mut job, &|job| job.txn_reparent(wrapping, aside, 0), true);
    let remove = |job: &mut Job| {
        job.txn_remove_begin(wrapping);
        while !job.txn_remove_step() {}
    };
    undone(&mut job, &remove, true);
}
