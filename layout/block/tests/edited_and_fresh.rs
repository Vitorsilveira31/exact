//! Edited layouts equal a fresh layout of the edited tree. Whole turns let the cold paths
//! answer; a fresh layout a step at a time is the general solvers'.
use exact_layout::*;
use std::rc::Rc;

fn px(n: f32) -> LengthValue {
    LengthValue::Px(n)
}

fn units(n: i32) -> LayoutUnit {
    LayoutUnit::from_raw(n * 64)
}

fn style(display: Display) -> BoxStyle {
    BoxStyle {
        display,
        ..Default::default()
    }
}

fn sized(width: LengthValue, height: LengthValue) -> BoxStyle {
    BoxStyle {
        size: [width, height],
        ..style(Display::Block)
    }
}

fn grid(display: Display, columns: usize) -> BoxStyle {
    let mut s = style(display);
    s.grid.columns = (0..columns)
        .map(|_| {
            GridTrackSize::MinMax(Box::new((
                GridTrackSize::Length(px(0.)),
                GridTrackSize::Fr(1.),
            )))
        })
        .collect();
    s
}

/// This many words of 40 by 16.
struct Words(i32);
impl MeasureLeaf for Words {
    fn natural_block_is_final(&self) -> bool {
        true
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        let width = known[0].unwrap_or(units(40 * self.0));
        let fit = (width.raw() / 64 / 40).max(1);
        let natural = units(16 * ((self.0 + fit - 1) / fit));
        let mut metrics = LeafMetrics::fixed([width, known[1].unwrap_or(natural)]);
        metrics.contributions[1] = MinMaxSizes::fixed(natural);
        if known[0].is_none() {
            metrics.contributions[0].min_content = units(40);
        }
        Ok(metrics)
    }
}

struct Node(BoxStyle, i32, Vec<Node>);

fn text(mut s: BoxStyle, words: i32) -> Node {
    s.leaf_sizing = LeafSizing::BlockText;
    Node(s, words, vec![])
}

fn node(s: BoxStyle, children: Vec<Node>) -> Node {
    Node(s, 0, children)
}

fn insert(tree: &mut SimpleTree, parent: Option<NodeKey>, node: &Node, all: &mut Vec<NodeKey>) {
    let key = tree.insert(parent, node.0.clone());
    all.push(key);
    if node.1 > 0 {
        let epoch = tree.epoch(key);
        tree.set_measured_leaf(key, epoch, Some(Rc::new(Words(node.1))))
            .unwrap();
    }
    for child in &node.2 {
        insert(tree, Some(key), child, all);
    }
}

/// A change to the box at an index in tree order.
enum Edit {
    Style(usize, BoxStyle),
    Text(usize, i32),
}

type Boxes = Vec<(NodeKey, LayoutPoint, LayoutSize, LayoutRect)>;

fn boxes(job: &LayoutSession, id: FragmentId, at: LayoutPoint, out: &mut Boxes) {
    let id = job.published_child(id);
    let children: Vec<_> = job.arena().with(id, |f| {
        out.push((f.node, at, f.size, f.overflow));
        f.children.iter().copied().collect()
    });
    for child in children {
        boxes(job, child.fragment, child.offset, out);
    }
}

#[derive(Clone, Copy, PartialEq)]
enum Lay {
    /// After the first layout and each edit.
    Edited,
    /// Once, with every edit made.
    Fresh,
    FreshInSteps,
}

fn turns(root: &Node, edits: &[Edit], how: Lay) -> Vec<Boxes> {
    let fresh = how != Lay::Edited;
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
    registry.flex = exact_layout_flex::flex_factory;
    exact_layout_grid::register_grid(&mut registry);
    registry.register_measured_leaves();
    let (mut tree, mut all) = (SimpleTree::default(), vec![]);
    insert(&mut tree, None, root, &mut all);
    let words = |n: i32| -> Option<Rc<dyn MeasureLeaf>> { Some(Rc::new(Words(n))) };
    if fresh {
        for edit in edits {
            match edit {
                Edit::Style(i, s) => tree.set_style(all[*i], s.clone()),
                Edit::Text(i, n) => {
                    let epoch = tree.epoch(all[*i]);
                    tree.set_measured_leaf(all[*i], epoch, words(*n)).unwrap();
                }
            }
        }
    }
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry);
    let mut out = vec![];
    let after = if fresh { &[] } else { edits };
    for edit in core::iter::once(None).chain(after.iter().map(Some)) {
        job.begin_txn();
        match edit {
            None => {}
            Some(Edit::Style(i, s)) => job.txn_set_style(all[*i], s.clone()),
            Some(Edit::Text(i, n)) => job.txn_set_leaf(all[*i], words(*n)),
        }
        let space = ConstraintSpace {
            available: [Available::Definite(units(320)), Available::MaxContent],
            percent_basis: [Some(units(320)), None],
            new_formatting_context: true,
            ..Default::default()
        };
        let solver = job.tree().style(all[0]).display.child_solver();
        let (roots, slices) = ([(all[0], space, solver)], LayoutCheckpoints::default());
        let mut task = job.txn_revalidate_roots(&roots, &slices);
        if how == Lay::FreshInSteps {
            while slices
                .poll(task.as_mut(), &mut Budget::new(1))
                .map(Result::unwrap)
                .is_pending()
            {}
        } else {
            slices
                .run_to_completion(task.as_mut(), &mut Budget::new(u32::MAX))
                .unwrap();
        }
        drop(task);
        while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
        let mut now = vec![];
        let accepted = job.accepted_fragment(all[0]).unwrap();
        boxes(&job, accepted, LayoutPoint::default(), &mut now);
        out.push(now);
    }
    out
}

#[track_caller]
fn assert_fresh(root: Node, edits: &[Edit]) {
    let edited = turns(&root, edits, Lay::Edited);
    for n in 1..=edits.len() {
        for how in [Lay::Fresh, Lay::FreshInSteps] {
            assert_eq!(edited[n], turns(&root, &edits[..n], how)[0], "edit {n}");
        }
    }
}

fn padded(n: f32) -> BoxStyle {
    BoxStyle {
        padding: [px(n); 4],
        ..style(Display::Block)
    }
}

/// An item of a percentage height is laid out at the row's, which its content gave.
#[test]
fn a_grid_row_follows_the_content_of_an_item_of_a_percentage_height() {
    let item = || {
        node(
            style(Display::Block),
            vec![node(sized(LengthValue::Auto, px(16.)), vec![])],
        )
    };
    let mut percent = sized(LengthValue::Auto, LengthValue::Percent(0.5));
    percent.overflow = [Overflow::Hidden; 2];
    assert_fresh(
        node(grid(Display::Grid, 2), vec![item(), item()]),
        &[
            Edit::Style(3, sized(LengthValue::Auto, px(2.))),
            Edit::Style(1, percent),
            Edit::Style(2, sized(LengthValue::Auto, px(40.))),
            Edit::Style(2, sized(LengthValue::Auto, px(6.))),
        ],
    );
}

#[test]
fn a_grid_item_fitted_to_its_text_follows_it() {
    let mut fitted = style(Display::Block);
    fitted.grid_item.justify_self = GridAlignment::Standard(AlignSelf::End);
    for display in [Display::Grid, Display::GridLanes] {
        for height in [LengthValue::Auto, px(20.)] {
            let item = BoxStyle {
                size: [LengthValue::Auto, height],
                ..fitted.clone()
            };
            assert_fresh(
                node(grid(display, 1), vec![text(item, 5)]),
                &[Edit::Text(1, 1), Edit::Text(1, 3)],
            );
        }
    }
}

#[test]
fn a_block_beside_hidden_ones_keeps_its_place_after_an_edit() {
    let hidden = |pad| BoxStyle {
        display: Display::None,
        ..padded(pad)
    };
    let mut children = vec![node(hidden(0.), vec![])];
    children.extend((0..3).map(|_| text(style(Display::Block), 5)));
    let mut moved = style(Display::Block);
    moved.margin[0] = px(7.);
    assert_fresh(
        node(style(Display::Block), children),
        &[Edit::Style(1, hidden(3.)), Edit::Style(4, moved)],
    );
}

/// `count` boxes 10 tall, each around one as tall.
fn rows(count: usize) -> Vec<Node> {
    let inner = || node(sized(LengthValue::Auto, px(10.)), vec![]);
    (0..count)
        .map(|_| node(style(Display::Block), vec![inner()]))
        .collect()
}

#[test]
fn a_last_block_moved_by_an_inset_does_not_lengthen_its_container() {
    let mut moved = style(Display::Block);
    moved.position = Position::Relative;
    moved.inset[0] = px(1.);
    let mut unmoved = style(Display::Block);
    unmoved.flex_grow = 1.;
    assert_fresh(
        node(padded(3.), rows(18)),
        &[Edit::Style(35, moved), Edit::Style(7, unmoved)],
    );
}

/// What an earlier box overflowed was inside its container until a later one got shorter.
#[test]
fn overflow_shows_once_its_container_is_shorter() {
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    let mut lines = style(Display::Flex);
    lines.flex_wrap = FlexWrap::Wrap;
    for container in [style(Display::Block), column, lines, grid(Display::Grid, 1)] {
        let mut children = rows(20);
        let wide = sized(LengthValue::Percent(1.), LengthValue::Auto);
        for child in &mut children {
            child.0 = wide.clone();
        }
        // Reaches 30 below its box, 20 above the bottom of the last one.
        children[17] = node(
            sized(LengthValue::Percent(1.), px(10.)),
            vec![node(sized(LengthValue::Auto, px(40.)), vec![])],
        );
        children[19].2[0].0.size[1] = px(40.);
        assert_fresh(
            node(container, children),
            &[Edit::Style(40, sized(LengthValue::Auto, px(5.)))],
        );
    }
}

#[test]
fn a_grid_held_at_its_maximum_height_sizes_its_rows_for_it() {
    let mut limited = grid(Display::Grid, 1);
    limited.max_size[1] = px(20.);
    let mut clipped = style(Display::Block);
    clipped.overflow = [Overflow::Hidden; 2];
    let row = |width| BoxStyle {
        size: [px(width), LengthValue::Auto],
        ..style(Display::Flex)
    };
    let item = |s: &BoxStyle| BoxStyle {
        size: [px(80.), LengthValue::Auto],
        ..s.clone()
    };
    let mut column = style(Display::Flex);
    column.flex_direction = FlexDirection::Column;
    assert_fresh(
        node(
            row(300.),
            vec![node(item(&limited), vec![text(clipped, 5)])],
        ),
        &[Edit::Style(0, row(310.)), Edit::Style(0, column)],
    );
}

/// A width the container had before finds its old layout again, not what it recorded then.
#[test]
fn a_box_is_not_asked_a_question_from_another_width() {
    let width = |w| sized(px(w), LengthValue::Auto);
    let hidden = |pad| BoxStyle {
        display: Display::None,
        ..padded(pad)
    };
    let tree = node(
        width(320.),
        vec![node(
            style(Display::Block),
            vec![node(
                style(Display::Block),
                vec![text(style(Display::Block), 5), node(hidden(0.), vec![])],
            )],
        )],
    );
    assert_fresh(
        tree,
        &[
            Edit::Style(0, width(200.)),
            Edit::Style(0, width(310.)),
            Edit::Style(0, width(200.)),
            Edit::Style(4, hidden(1.)),
            Edit::Text(3, 6),
        ],
    );
}

/// The line weighs the width of a text's content where a limit holds the text itself.
#[test]
fn a_text_held_at_a_limit_still_gives_its_line_its_content_width() {
    let mut row = style(Display::Flex);
    row.size[0] = px(130.);
    let mut most = style(Display::Block);
    most.max_size[0] = px(116.);
    most.size[1] = LengthValue::Percent(0.5);
    most.max_size[1] = px(40.);
    let edits = [Edit::Text(2, 4), Edit::Text(2, 7)];
    let beside = || text(style(Display::Block), 5);
    assert_fresh(node(row.clone(), vec![beside(), text(most, 5)]), &edits);

    let mut least = style(Display::Block);
    least.min_size[0] = px(100.);
    least.flex_grow = 1.;
    row.size[0] = px(320.);
    let mut grows = style(Display::Block);
    grows.flex_grow = 1.;
    assert_fresh(
        node(row, vec![text(grows, 2), text(least, 1)]),
        &[Edit::Text(2, 2), Edit::Text(2, 1)],
    );
}
