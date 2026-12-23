//! Trees whose boxes once depended on the solver that laid them out. A whole budget lets
//! the cold paths answer; a budget of one step leaves every box to the general solvers.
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

fn columns(display: Display, tracks: &[f32]) -> BoxStyle {
    let mut s = style(display);
    s.grid.columns = tracks
        .iter()
        .map(|&w| GridTrackSize::Length(px(w)))
        .collect();
    s
}

fn justify(mut s: BoxStyle, value: AlignSelf) -> BoxStyle {
    s.grid_item.justify_self = GridAlignment::Standard(value);
    s
}

/// Five words of 40 by 16.
struct Words;
impl MeasureLeaf for Words {
    fn natural_block_is_final(&self) -> bool {
        true
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        let width = known[0].unwrap_or(units(200));
        let fit = (width.raw() / 64 / 40).max(1);
        let natural = units(16 * ((5 + fit - 1) / fit));
        let mut metrics = LeafMetrics::fixed([width, known[1].unwrap_or(natural)]);
        metrics.contributions[1] = MinMaxSizes::fixed(natural);
        if known[0].is_none() {
            metrics.contributions[0].min_content = units(40);
        }
        Ok(metrics)
    }
}

struct Node(BoxStyle, bool, Vec<Node>);

fn text(mut s: BoxStyle) -> Node {
    s.display = Display::Block;
    s.leaf_sizing = LeafSizing::BlockText;
    Node(s, true, vec![])
}

fn node(s: BoxStyle, children: Vec<Node>) -> Node {
    Node(s, false, children)
}

fn insert(tree: &mut SimpleTree, parent: Option<NodeKey>, node: &Node) -> NodeKey {
    let key = tree.insert(parent, node.0.clone());
    if node.1 {
        let epoch = tree.epoch(key);
        tree.set_measured_leaf(key, epoch, Some(Rc::new(Words)))
            .unwrap();
    }
    for child in &node.2 {
        insert(tree, Some(key), child);
    }
    key
}

fn registry() -> SolverRegistry {
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
    registry.flex = exact_layout_flex::flex_factory;
    exact_layout_grid::register_grid(&mut registry);
    registry.register_measured_leaves();
    registry
}

fn viewport() -> ConstraintSpace {
    let width = units(320);
    ConstraintSpace {
        available: [Available::Definite(width), Available::MaxContent],
        percent_basis: [Some(width), None],
        new_formatting_context: true,
        ..Default::default()
    }
}

fn solve(root: &Node, budget: u32) -> CanonicalTree {
    let mut tree = SimpleTree::default();
    let key = insert(&mut tree, None, root);
    let solver = tree.style(key).display.child_solver();
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    job.start(key, viewport(), solver).unwrap();
    loop {
        match job.step(&mut Budget::new(budget)) {
            Poll::Yielded => {}
            Poll::Done(answer) => return canonicalize_fragment_tree(job.arena(), answer.root),
            _ => panic!("the layout was refused"),
        }
    }
}

/// Checks each box's `[x, y, width, height]` in its parent, in tree order, on both paths.
#[track_caller]
fn assert_boxes(root: Node, expected: &[[f32; 4]]) {
    fn walk(tree: &CanonicalTree, id: FragmentId, at: LayoutPoint, out: &mut Vec<[f32; 4]>) {
        let f = &tree.fragments[id.0 as usize];
        let value = |v: LayoutUnit| v.raw() as f32 / 64.;
        out.push([at.x, at.y, f.size.width, f.size.height].map(value));
        for child in f.children.iter() {
            walk(tree, child.fragment, child.offset, out);
        }
    }
    for (path, budget) in [("cold", u32::MAX), ("general", 1)] {
        let tree = solve(&root, budget);
        let mut boxes = vec![];
        walk(&tree, tree.root, LayoutPoint::default(), &mut boxes);
        assert_eq!(boxes, expected, "{path}");
    }
}

/// CSS Grid 3 §6.2 aligns in the grid axis as a grid does, and CSS Grid 2 §6.2 sizes an
/// item that does not stretch as fit-content.
#[test]
fn a_grid_lanes_item_that_does_not_stretch_fits_its_content() {
    let lanes = |item| node(columns(Display::GridLanes, &[50.]), vec![item]);
    let end = |s| justify(s, AlignSelf::End);
    assert_boxes(
        lanes(text(end(BoxStyle::default()))),
        &[[0., 0., 320., 80.], [0., 0., 50., 80.]],
    );
    let mut auto_margin = BoxStyle::default();
    auto_margin.margin[3] = LengthValue::Auto;
    assert_boxes(
        lanes(text(auto_margin)),
        &[[0., 0., 320., 80.], [0., 0., 50., 80.]],
    );
    let mut padded = style(Display::Block);
    padded.padding = [px(3.); 4];
    assert_boxes(
        lanes(node(end(padded), vec![])),
        &[[0., 0., 320., 6.], [44., 0., 6., 6.]],
    );
    let mut inner = style(Display::Block);
    inner.size = [px(20.), px(9.)];
    assert_boxes(
        lanes(node(end(style(Display::Block)), vec![node(inner, vec![])])),
        &[[0., 0., 320., 9.], [30., 0., 20., 9.], [0., 0., 20., 9.]],
    );
}

/// The explicit tracks of a grid exist without items (CSS Grid 2 §7.1), so they size it.
#[test]
fn a_childless_grid_has_the_size_of_its_tracks() {
    let grid = || node(columns(Display::Grid, &[30., 20.]), vec![]);
    assert_boxes(
        node(
            style(Display::Flex),
            vec![node(style(Display::Block), vec![grid()])],
        ),
        &[[0., 0., 320., 0.], [0., 0., 50., 0.], [0., 0., 50., 0.]],
    );
    let centred = justify(columns(Display::Grid, &[50.]), AlignSelf::Center);
    assert_boxes(
        node(columns(Display::Grid, &[90.]), vec![node(centred, vec![])]),
        &[[0., 0., 320., 0.], [20., 0., 50., 0.]],
    );
    let mut rows = style(Display::Grid);
    rows.grid.rows = vec![GridTrackSize::Length(px(35.))];
    assert_boxes(
        node(
            columns(Display::Grid, &[50.]),
            vec![node(rows.clone(), vec![])],
        ),
        &[[0., 0., 320., 35.], [0., 0., 50., 35.]],
    );
    rows.position = Position::Absolute;
    rows.inset = [px(0.), px(0.), LengthValue::Auto, px(0.)];
    let mut root = style(Display::Block);
    root.position = Position::Relative;
    assert_boxes(
        node(root, vec![node(rows, vec![])]),
        &[[0., 0., 320., 0.], [0., 0., 320., 35.]],
    );
}

/// Checks `read` of the root's fragment on both paths.
#[track_caller]
fn assert_root<T: PartialEq + std::fmt::Debug>(root: Node, read: fn(&Fragment) -> T, expected: T) {
    for (path, budget) in [("cold", u32::MAX), ("general", 1)] {
        let tree = solve(&root, budget);
        assert_eq!(
            read(&tree.fragments[tree.root.0 as usize]),
            expected,
            "{path}"
        );
    }
}

/// Content past a maximum height overflows the box (CSS Overflow 3 §2.2).
#[test]
fn grid_lanes_content_past_the_maximum_height_overflows() {
    let mut lanes = columns(Display::GridLanes, &[50.]);
    lanes.max_size[1] = px(50.);
    assert_root(
        node(lanes, vec![text(style(Display::Block))]),
        |f| [f.size.height, f.overflow.height],
        [50, 80].map(units),
    );
}

/// The in-flow bounds take no part of a relative offset, and a box without area adds no
/// overflow of its own (CSS Overflow 3 §2.2).
#[test]
fn a_relative_offset_moves_only_the_overflow_a_grid_item_has() {
    let scrolled = |height: f32| {
        let mut grid = columns(Display::Grid, &[50.]);
        grid.overflow = [Overflow::Hidden; 2];
        let mut item = style(Display::Block);
        item.position = Position::Relative;
        item.inset[0] = px(2.);
        item.size[1] = px(height);
        node(grid, vec![node(item, vec![])])
    };
    let height = |f: &Fragment| f.scroll.as_ref().unwrap().overflow.height;
    assert_root(scrolled(0.), height, units(0));
    assert_root(scrolled(5.), height, units(7));
}

/// A grid-lanes scroll container scrolls what a grid does: the lanes, the items' margin
/// boxes and its end padding (CSS Overflow 3 §2.2).
#[test]
fn a_grid_lanes_scroll_container_has_scroll_geometry() {
    let lanes = |tracks: &[f32], child: Vec<Node>| {
        let mut lanes = columns(Display::GridLanes, tracks);
        lanes.overflow = [Overflow::Hidden; 2];
        lanes.padding = [px(3.); 4];
        lanes.size = [px(100.), px(20.)];
        node(lanes, child)
    };
    let item = |top: f32| {
        let mut s = style(Display::Block);
        s.size[1] = px(25.);
        s.margin = [px(2.); 4];
        s.position = Position::Relative;
        s.inset[0] = px(top);
        vec![node(s, vec![])]
    };
    let scrolled = |f: &Fragment| {
        let overflow = f.scroll.as_ref().unwrap().overflow;
        [overflow.width, overflow.height]
    };
    assert_root(lanes(&[50.], vec![]), scrolled, [106, 26].map(units));
    assert_root(lanes(&[50.], item(0.)), scrolled, [106, 35].map(units));
    assert_root(
        lanes(&[50., 400.], item(40.)),
        scrolled,
        [456, 70].map(units),
    );
}

/// A grid's tracks are scrollable without items (CSS Grid 2 §7.1, CSS Overflow 3 §2.2).
#[test]
fn a_childless_grid_scrolls_to_its_columns() {
    for display in [Display::Grid, Display::GridLanes] {
        let mut grid = columns(display, &[50.]);
        grid.overflow = [Overflow::Hidden; 2];
        grid.size = [px(20.), px(5.)];
        grid.position = Position::Absolute;
        grid.inset = [px(0.), LengthValue::Auto, LengthValue::Auto, px(0.)];
        let mut root = style(Display::Block);
        root.position = Position::Relative;
        let root = node(root, vec![node(grid, vec![])]);
        for budget in [u32::MAX, 1] {
            let tree = solve(&root, budget);
            let mut scrolled = tree.fragments.iter().filter_map(|f| f.scroll.as_ref());
            assert_eq!(scrolled.next().unwrap().overflow.width, units(50));
        }
    }
}

/// A minimum wider than the preferred size sets the item's contribution to its column
/// (CSS Sizing 3 §5.2), as it sets the item's own width.
#[test]
fn a_minimum_width_past_the_preferred_width_widens_its_column() {
    let grid = |columns| {
        let mut grid = style(Display::Grid);
        grid.grid.columns = columns;
        grid
    };
    let px_track = GridTrackSize::Length(px(50.));
    let flexible = vec![
        GridTrackSize::Fr(2.),
        px_track.clone(),
        GridTrackSize::Fr(1.),
    ];
    let mut item = style(Display::Block);
    item.size[0] = px(50.);
    item.min_size[0] = px(100.);
    let empty = || node(style(Display::Block), vec![]);
    assert_boxes(
        node(
            grid(flexible),
            vec![empty(), empty(), node(item.clone(), vec![])],
        ),
        &[
            [0., 0., 320., 0.],
            [0., 0., 170., 0.],
            [170., 0., 50., 0.],
            [220., 0., 100., 0.],
        ],
    );
    let mut auto = grid(vec![GridTrackSize::Auto, px_track]);
    auto.size[0] = px(120.);
    assert_boxes(
        node(auto, vec![node(item, vec![]), empty()]),
        &[[0., 0., 120., 0.], [0., 0., 100., 0.], [100., 0., 50., 0.]],
    );
}

type Placed = (LayoutSize, LayoutRect, Vec<LayoutPoint>);

fn placed(f: &Fragment) -> Placed {
    let children = f.children.iter().map(|c| c.offset).collect();
    (f.size, f.overflow, children)
}

/// Checks that a turn which sets the style of the box at `path` lays every box out as a
/// general layout of the edited tree does.
#[track_caller]
fn assert_edit(mut root: Node, path: &[usize], edited: BoxStyle) {
    fn published(job: &LayoutSession, id: FragmentId, out: &mut Vec<Placed>) {
        let fragment = job.arena().get(job.published_child(id));
        out.push(placed(&fragment));
        for child in fragment.children.iter() {
            published(job, child.fragment, out);
        }
    }
    fn fresh(tree: &CanonicalTree, id: FragmentId, out: &mut Vec<Placed>) {
        let fragment = &tree.fragments[id.0 as usize];
        out.push(placed(fragment));
        for child in fragment.children.iter() {
            fresh(tree, child.fragment, out);
        }
    }
    let mut tree = SimpleTree::default();
    let key = insert(&mut tree, None, &root);
    let target = path.iter().fold(key, |k, &i| tree.children(k)[i]);
    let roots = [(key, viewport(), tree.style(key).display.child_solver())];
    let mut job = LayoutReleases::default().into_job(1, 1, tree, registry());
    for edit in [None, Some(edited.clone())] {
        job.begin_txn();
        if let Some(style) = edit {
            job.txn_set_style(target, style);
        }
        let slices = LayoutCheckpoints::default();
        let mut task = job.txn_revalidate_roots(&roots, &slices);
        slices
            .run_to_completion(task.as_mut(), &mut Budget::new(u32::MAX))
            .unwrap();
        drop(task);
        while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
    }
    let mut after = vec![];
    published(&job, job.accepted_fragment(key).unwrap(), &mut after);

    path.iter().fold(&mut root, |node, &i| &mut node.2[i]).0 = edited;
    let tree = solve(&root, 1);
    let mut expected = vec![];
    fresh(&tree, tree.root, &mut expected);
    assert_eq!(after, expected);
}

/// A record of the lanes numbers their items as the container's children.
#[test]
fn an_edit_beside_a_hidden_grid_lanes_item_places_each_item_once() {
    let hidden = node(style(Display::None), vec![]);
    let item = node(style(Display::Block), vec![]);
    let mut taller = style(Display::Block);
    taller.size[1] = px(100.);
    assert_edit(
        node(columns(Display::GridLanes, &[50.]), vec![hidden, item]),
        &[1],
        taller,
    );
}

/// Margins that collapse through a box move it above the content before it, or end its
/// parent's content inside it (CSS 2 §8.3.1). Either way it overflows its parent.
#[test]
fn an_edit_keeps_the_overflow_a_collapsed_negative_margin_makes() {
    for side in [0, 2] {
        let mut inner = style(Display::Block);
        inner.margin[side] = px(-4.);
        inner.size[1] = px(2.);
        let mut taller = inner.clone();
        taller.size[1] = px(3.);
        let block = |children| node(style(Display::Block), children);
        assert_edit(
            block(vec![block(vec![node(inner, vec![])])]),
            &[0, 0],
            taller,
        );
    }
}

#[test]
fn a_childless_absolute_box_shrinks_to_its_content() {
    let place = |mut s: BoxStyle| {
        s.position = Position::Absolute;
        s.inset = [px(0.), px(10.), LengthValue::Auto, LengthValue::Auto];
        s.padding = [px(5.); 4];
        s
    };
    let mut root = style(Display::Block);
    root.position = Position::Relative;
    root.size[1] = px(100.);
    assert_boxes(
        node(
            root,
            vec![
                node(place(style(Display::Block)), vec![]),
                text(place(style(Display::Block))),
                node(place(columns(Display::Grid, &[50.])), vec![]),
            ],
        ),
        &[
            [0., 0., 320., 100.],
            [300., 0., 10., 10.],
            [100., 0., 210., 26.],
            [250., 0., 60., 10.],
        ],
    );
}

/// A 100 by 80 box with absolute texts, whose insets are top, right, bottom and left.
fn absolute_texts(mut root: BoxStyle, insets: &[[Option<f32>; 4]]) -> Node {
    root.position = Position::Relative;
    root.size = [px(100.), px(80.)];
    let children = insets.iter().map(|inset| {
        let mut s = style(Display::Block);
        s.position = Position::Absolute;
        s.inset = inset.map(|v| v.map_or(LengthValue::Auto, px));
        text(s)
    });
    node(root, children.collect())
}

/// The shrink-to-fit width of CSS Positioned Layout 3 §5.1: the content's, but no more than
/// the room the insets leave, and no less than one word. The boxes are Chromium's.
#[test]
fn an_absolute_text_wraps_in_the_room_its_insets_leave() {
    let top = Some(0.);
    let insets = [
        [top, None, None, Some(0.)],
        [top, Some(10.), None, None],
        [top, Some(-20.), None, None],
        [top, None, None, Some(90.)],
        [top, None, None, Some(0.)],
        [top, None, None, Some(0.)],
    ];
    let mut root = absolute_texts(style(Display::Block), &insets);
    root.2[1].0.padding = [px(5.); 4];
    root.2[4].0.max_size[0] = px(60.);
    root.2[5].0.overflow = [Overflow::Hidden; 2];
    root.2[5].0.size[1] = px(20.);
    assert_boxes(
        root,
        &[
            [0., 0., 100., 80.],
            [0., 0., 100., 48.],
            [0., 0., 90., 58.],
            [0., 0., 120., 32.],
            [90., 0., 40., 80.],
            [0., 0., 60., 80.],
            [0., 0., 100., 20.],
        ],
    );

    let mut centred = style(Display::Flex);
    centred.align_items = AlignItems::Center;
    centred.justify_content = JustifyContent::Center;
    assert_boxes(
        absolute_texts(centred, &[[None; 4], [Some(10.), None, None, None]]),
        &[
            [0., 0., 100., 80.],
            [0., 16., 100., 48.],
            [0., 10., 100., 48.],
        ],
    );
    for root in [style(Display::Block), columns(Display::Grid, &[100.])] {
        assert_boxes(
            absolute_texts(root, &[[None; 4]]),
            &[[0., 0., 100., 80.], [0., 0., 100., 48.]],
        );
    }
}

#[test]
fn an_absolute_text_wraps_again_after_an_edit_or_a_resize() {
    for display in [Display::Block, Display::Flex, Display::Grid] {
        for inset in [[Some(0.), None, None, Some(0.)], [None; 4]] {
            let root = || absolute_texts(style(display), &[inset]);
            for width in [60., 300.] {
                let mut resized = root().0;
                resized.size[0] = px(width);
                assert_edit(root(), &[], resized);
            }
            let mut moved = root().2[0].0.clone();
            moved.inset = [px(0.), px(30.), LengthValue::Auto, LengthValue::Auto];
            assert_edit(root(), &[0], moved);
        }
    }
}

/// An item's containing block has the container's height in the stacking axis
/// (CSS Grid 3 §4.4), and a percentage needs that height to be definite.
#[test]
fn a_grid_lanes_item_resolves_percentages_against_a_definite_height() {
    let lanes = |height| {
        let mut half = style(Display::Block);
        half.size[1] = LengthValue::Percent(0.5);
        let mut minimum = style(Display::Block);
        minimum.min_size[1] = LengthValue::Percent(0.75);
        let mut moved = style(Display::Block);
        moved.position = Position::Relative;
        moved.inset[0] = LengthValue::Percent(0.25);
        let mut content = style(Display::Block);
        content.size[1] = px(20.);
        let mut lanes = columns(Display::GridLanes, &[50., 40., 40.]);
        lanes.size[1] = height;
        let moved = node(moved, vec![node(content, vec![])]);
        node(lanes, vec![node(half, vec![]), text(minimum), moved])
    };
    assert_boxes(
        lanes(px(120.)),
        &[
            [0., 0., 320., 120.],
            [0., 0., 50., 60.],
            [50., 0., 40., 90.],
            [90., 30., 40., 20.],
            [0., 0., 40., 20.],
        ],
    );
    assert_boxes(
        lanes(LengthValue::Auto),
        &[
            [0., 0., 320., 80.],
            [0., 0., 50., 0.],
            [50., 0., 40., 80.],
            [90., 0., 40., 20.],
            [0., 0., 40., 20.],
        ],
    );
    for (from, to) in [
        (px(120.), px(200.)),
        (px(120.), LengthValue::Auto),
        (LengthValue::Auto, px(120.)),
    ] {
        assert_edit(lanes(from), &[], lanes(to).0);
    }
}

/// The first lane is at the start edge, which is the right one in right-to-left text.
#[test]
fn right_to_left_grid_lanes_start_at_the_right_edge() {
    fn right_to_left(mut root: Node) -> Node {
        root.0.writing.direction = Direction::Rtl;
        root.2 = root.2.into_iter().map(right_to_left).collect();
        root
    }
    let item = |width, height| {
        let mut s = style(Display::Block);
        s.size = [width, px(height)];
        s
    };
    let mut spanning = item(LengthValue::Auto, 10.);
    spanning.grid_item.placement[0] = [GridLine::Span(2), GridLine::Auto];
    spanning.position = Position::Relative;
    spanning.inset[3] = px(5.);
    let mut container = columns(Display::GridLanes, &[50., 50.]);
    container.grid_container.flow_tolerance = GridFlowTolerance::Length(px(0.));
    let root = || {
        let items = [
            item(LengthValue::Auto, 20.),
            item(LengthValue::Auto, 30.),
            item(px(20.), 10.),
            spanning.clone(),
        ];
        let items = items.map(|s| node(s, vec![])).into();
        node(
            style(Display::Block),
            vec![right_to_left(node(container.clone(), items))],
        )
    };
    assert_boxes(
        root(),
        &[
            [0., 0., 320., 40.],
            [0., 0., 320., 40.],
            [270., 0., 50., 20.],
            [220., 0., 50., 30.],
            [300., 20., 20., 10.],
            [225., 30., 100., 10.],
        ],
    );
    let mut narrower = root().2.remove(0).0;
    narrower.size[0] = px(200.);
    assert_edit(root(), &[0], narrower);
    let mut taller = root().2.remove(0).2.remove(0).0;
    taller.size[1] = px(45.);
    assert_edit(root(), &[0, 0], taller);
}

/// Content past the left edge can be scrolled to, as the inline end is there.
#[test]
fn right_to_left_grid_lanes_scroll_to_the_left() {
    let mut container = columns(Display::GridLanes, &[70., 70.]);
    container.grid_container.flow_tolerance = GridFlowTolerance::Length(px(0.));
    container.writing.direction = Direction::Rtl;
    container.size = [px(100.), px(40.)];
    container.padding = [px(5.); 4];
    container.overflow = [Overflow::Hidden; 2];
    let mut first = style(Display::Block);
    first.writing = container.writing;
    first.size[1] = px(20.);
    let mut second = first.clone();
    second.size[1] = px(60.);
    second.margin = [px(3.); 4];
    let items = vec![node(first, vec![]), node(second, vec![])];
    let root = node(style(Display::Block), vec![node(container, items)]);
    for budget in [u32::MAX, 1] {
        let tree = solve(&root, budget);
        let scroll = tree.fragments.iter().find_map(|f| f.scroll.as_deref());
        let expected = LayoutRect {
            x: units(-40),
            y: units(0),
            width: units(150),
            height: units(76),
        };
        assert_eq!(scroll.unwrap().overflow, expected);
    }
}
