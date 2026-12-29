//! The host of a text of given size is asked only where a box around it reads the text's baseline or
//! how far its lines reach past it.
use super::*;

/// Three words in a box that one of them does not fit: they reach 10 past its side and 38 past its
/// bottom, and have a baseline.
fn low_text(edit: impl FnOnce(&mut BoxStyle)) -> Node {
    let mut low = sized(px(30.), px(10.));
    edit(&mut low);
    text(low, -3)
}

/// The indices of the boxes of [`page`].
const PAGE: usize = 0;
const AROUND: usize = 1;
const INNER: usize = 2;
const TEXT: usize = 3;
const OTHER: usize = 4;

/// The text in two boxes, beside a taller item, which a baseline would move.
fn page() -> Node {
    let mut other = sized(px(20.), px(40.));
    other.margin[0] = px(5.);
    let inner = node(style(Display::Block), vec![low_text(|_| {})]);
    let around = node(flex(FlexDirection::Row), vec![inner, node(other, vec![])]);
    node(style(Display::Block), vec![around])
}

fn changed(mut s: BoxStyle, edit: impl FnOnce(&mut BoxStyle)) -> BoxStyle {
    edit(&mut s);
    s
}

/// How often the hosts are asked for a first layout of `root`, by both solvers.
fn asked(root: &Node, edits: &[Edit]) -> [u32; 2] {
    [Lay::Fresh, Lay::FreshInSteps].map(|how| {
        let before = MEASURED.get();
        turns(&in_width(320), root, edits, how);
        MEASURED.get() - before
    })
}

/// Lays `root` out before and after the edit, and after the way back. The host of its text is asked
/// only for the layout that reads it.
#[track_caller]
fn begins_to_read(root: Node, edit: Edit, back: Edit) {
    assert_eq!(asked(&root, &[])[1], 0, "read before the edit");
    fast_path_begins_to_read(root, edit, back);
}

/// For a text of whose height the general solver asks once in any case.
#[track_caller]
fn fast_path_begins_to_read(root: Node, edit: Edit, back: Edit) {
    assert_eq!(asked(&root, &[])[0], 0, "read before the edit");
    let read = asked(&root, core::slice::from_ref(&edit));
    assert!(read.iter().all(|&n| n > 0), "not read after the edit");
    let undone = Edit::Undone(vec![edit.clone()]);
    assert_fresh(root, &[undone, edit.clone(), back, edit]);
}

/// The edit of a style and its way back.
fn both_ways(at: usize, old: BoxStyle, edit: impl FnOnce(&mut BoxStyle)) -> [Edit; 2] {
    [
        Edit::Style(at, changed(old.clone(), edit)),
        Edit::Style(at, old),
    ]
}

#[test]
fn a_scroll_container_begins_to_read_the_lines_of_a_text() {
    for overflow in [Overflow::Auto, Overflow::Scroll, Overflow::Hidden] {
        for (at, old) in [
            (PAGE, style(Display::Block)),
            (AROUND, flex(FlexDirection::Row)),
            (INNER, style(Display::Block)),
        ] {
            let [edit, back] = both_ways(at, old, |s| s.overflow = [overflow; 2]);
            begins_to_read(page(), edit, back);
        }
    }
}

#[test]
fn items_begin_to_be_aligned_by_the_baseline_of_a_text() {
    for align in [AlignItems::Baseline, AlignItems::LastBaseline] {
        let row = flex(FlexDirection::Row);
        let [edit, back] = both_ways(AROUND, row, |s| s.align_items = align);
        begins_to_read(page(), edit, back);
    }
    for align in [AlignSelf::Baseline, AlignSelf::LastBaseline] {
        let block = style(Display::Block);
        let [edit, back] = both_ways(INNER, block, |s| s.align_self = align);
        begins_to_read(page(), edit, back);
    }
}

#[test]
fn grid_items_begin_to_be_aligned_by_the_baseline_of_a_text() {
    let baseline = GridAlignment::Standard(AlignSelf::Baseline);
    let mut root = page();
    let columns = grid(Display::Grid, 2);
    root.2[0].0 = columns.clone();
    let [edit, back] = both_ways(AROUND, columns, |s| s.grid_container.align_items = baseline);
    begins_to_read(root.clone(), edit, back);
    let block = style(Display::Block);
    let [edit, back] = both_ways(INNER, block, |s| s.grid_item.align_self = baseline);
    begins_to_read(root, edit, back);
}

/// A flex container does not align by the keywords that only grids read.
#[test]
fn an_item_goes_from_a_grid_baseline_to_one_that_a_row_reads() {
    let baseline = GridAlignment::Standard(AlignSelf::Baseline);
    let mut root = page();
    let of_grids = &mut root.2[0].2[0].0;
    of_grids.grid_item.justify_self = baseline;
    let [_, back] = both_ways(INNER, of_grids.clone(), |_| ());
    let read = changed(style(Display::Block), |s| {
        s.align_self = AlignSelf::Baseline
    });
    begins_to_read(root, Edit::Style(INNER, read), back);

    let mut root = page();
    let of_grids = &mut root.2[0].0;
    of_grids.grid_container.justify_items = baseline;
    let [_, back] = both_ways(AROUND, of_grids.clone(), |_| ());
    let read = changed(flex(FlexDirection::Row), |s| {
        s.align_items = AlignItems::Baseline
    });
    begins_to_read(root, Edit::Style(AROUND, read), back);
}

/// The box around the text scrolls, but a box between them clips its lines.
fn clipped_page(clips: usize) -> (Node, BoxStyle) {
    let mut root = page();
    root.2[0].0.overflow = [Overflow::Auto; 2];
    let clip = match clips {
        INNER => &mut root.2[0].2[0].0,
        _ => &mut root.2[0].2[0].2[0].0,
    };
    let shows = clip.clone();
    clip.overflow = [Overflow::Clip; 2];
    (root, shows)
}

#[test]
fn a_text_loses_the_clip_that_hid_its_lines_from_a_scroll_container() {
    for at in [INNER, TEXT] {
        let (root, shows) = clipped_page(at);
        let clips = changed(shows.clone(), |s| s.overflow = [Overflow::Clip; 2]);
        begins_to_read(root, Edit::Style(at, shows), Edit::Style(at, clips));
    }
}

/// A box that clips shows an absolute box in it that a box around both contains.
#[test]
fn a_clip_between_an_absolute_box_and_its_container_hides_nothing() {
    let (mut root, _) = clipped_page(INNER);
    root.2[0].0.position = Position::Relative;
    let text = &mut root.2[0].2[0].2[0].0;
    let flows = text.clone();
    let absolute = changed(flows.clone(), |s| s.position = Position::Absolute);
    begins_to_read(
        root.clone(),
        Edit::Style(TEXT, absolute.clone()),
        Edit::Style(TEXT, flows),
    );
    // The clip contains the box once it has a position.
    let inner = &mut root.2[0].2[0];
    inner.2[0].0 = absolute;
    let unplaced = inner.0.clone();
    inner.0.position = Position::Relative;
    let placed = inner.0.clone();
    begins_to_read(
        root,
        Edit::Style(INNER, unplaced),
        Edit::Style(INNER, placed),
    );
    // An absolute box shows the text in it.
    let mut root = page();
    root.0.position = Position::Relative;
    root.0.overflow = [Overflow::Auto; 2];
    root.2[0].0.overflow = [Overflow::Clip; 2];
    let inner = root.2[0].2[0].0.clone();
    let [edit, back] = both_ways(INNER, inner, |s| s.position = Position::Absolute);
    begins_to_read(root, edit, back);
}

/// The page with the text in a column that gives it all of its height.
fn page_of_shares(share: impl FnOnce(&mut BoxStyle)) -> (Node, [BoxStyle; 2]) {
    let mut root = page();
    let inner = &mut root.2[0].2[0];
    inner.0 = flex(FlexDirection::Column);
    inner.0.size[1] = px(60.);
    let text = &mut inner.2[0].0;
    text.size[1] = LengthValue::Auto;
    text.flex_basis = LengthValue::Percent(0.);
    text.flex_grow = 1.;
    text.min_size[1] = px(0.);
    share(text);
    let styles = [inner.0.clone(), text.clone()];
    (root, styles)
}

#[test]
fn a_text_no_longer_takes_a_share_of_a_column() {
    let edits: [(usize, &dyn Fn(&mut BoxStyle)); 5] = [
        (TEXT, &|s| s.flex_basis = LengthValue::Auto),
        (TEXT, &|s| s.min_size[1] = LengthValue::Auto),
        (INNER, &|s| s.flex_direction = FlexDirection::Row),
        (INNER, &|s| s.display = Display::Block),
        (INNER, &|s| s.overflow = [Overflow::Auto; 2]),
    ];
    for basis in [LengthValue::Percent(0.), px(0.), px(12.)] {
        for (at, edit) in edits {
            let (root, [column, text]) = page_of_shares(|s| s.flex_basis = basis);
            let old = if at == TEXT { text } else { column };
            let [edit, back] = both_ways(at, old, edit);
            fast_path_begins_to_read(root, edit, back);
        }
    }
    // A scroll container has no least height of its own.
    let scrolls = |s: &mut BoxStyle| {
        s.min_size[1] = LengthValue::Auto;
        s.overflow = [Overflow::Auto; 2];
    };
    let (root, [_, text]) = page_of_shares(scrolls);
    let [edit, back] = both_ways(TEXT, text, |s| s.overflow = [Overflow::Visible; 2]);
    fast_path_begins_to_read(root, edit, back);
}

/// Its height depends on its lines, so its host tells its baseline at the same time.
#[test]
fn a_text_that_does_not_take_a_share_of_its_column_has_a_known_baseline() {
    let own_heights: [&dyn Fn(&mut BoxStyle); 2] = [&|s| s.min_size[1] = LengthValue::Auto, &|s| {
        s.position = Position::Absolute
    }];
    for own_height in own_heights {
        let (root, _) = page_of_shares(own_height);
        for flex in FLEX_SOLVERS {
            let (mut job, all) = job(&root, flex);
            let (boxes, _) = lay(&mut job, all[0], |_| ()).unwrap();
            let is_text = |found: &&(NodeKey, Seen)| found.0 == all[TEXT];
            let (_, (.., [first, _])) = boxes.iter().find(is_text).unwrap();
            assert_eq!(*first, Some(units(12)));
        }
    }
}

/// Neither a box that contains absolute boxes nor one that clips the boxes in it contains a fixed one.
#[test]
fn a_fixed_text_is_read_by_no_box_that_does_not_contain_it() {
    let around: [&dyn Fn(&mut BoxStyle); 2] = [&|s| s.position = Position::Relative, &|s| {
        s.overflow = [Overflow::Clip; 2]
    }];
    for around in around {
        let mut root = page();
        root.2[0].2[0].2[0].0.position = Position::Fixed;
        around(&mut root.2[0].0);
        assert_eq!(asked(&root, &[]), [0; 2]);
    }
}

/// The way up from the text is longer than what is kept without an allocation.
#[test]
fn a_box_far_around_a_text_begins_to_read_it() {
    for depth in [14, 15, 16, 17, 40] {
        let mut root = page();
        for _ in 0..depth {
            root = node(style(Display::Block), vec![root]);
        }
        let [edit, back] = both_ways(0, root.0.clone(), |s| s.overflow = [Overflow::Auto; 2]);
        begins_to_read(root.clone(), edit, back);
        // The box in it hides the lines from it.
        root.2[0].0.overflow = [Overflow::Clip; 2];
        root.0.overflow = [Overflow::Auto; 2];
        assert_eq!(asked(&root, &[]), [0; 2]);
    }
}

#[test]
fn a_text_loses_its_height() {
    let mut low = page().2[0].2[0].2[0].0.clone();
    let given = low.clone();
    low.size[1] = LengthValue::Auto;
    begins_to_read(page(), Edit::Style(TEXT, low), Edit::Style(TEXT, given));
}

/// The text, and the box around it, move into a box that reads them.
#[test]
fn a_text_moves_to_where_it_is_read() {
    let mut scroller = sized(px(60.), px(60.));
    scroller.overflow = [Overflow::Auto; 2];
    let mut row = flex(FlexDirection::Row);
    row.align_items = AlignItems::Baseline;
    for reader in [scroller, row] {
        let mut root = page();
        let tall = sized(px(20.), px(30.));
        root.2.push(node(reader, vec![node(tall, vec![])]));
        let reader = OTHER + 1;
        for (at, from) in [(TEXT, INNER), (INNER, AROUND)] {
            let there = Edit::Move(at, reader, 0);
            begins_to_read(root.clone(), there, Edit::Move(at, from, 0));
        }
    }
}

/// A box as a host sees it: its place, size, scroll range, and first and last baseline.
type Seen = (
    LayoutPoint,
    LayoutSize,
    Option<LayoutRect>,
    [Option<LayoutUnit>; 2],
);

fn job(root: &Node, flex: SolverFactory) -> (LayoutSession, Vec<NodeKey>) {
    let mut registry = SolverRegistry::new(exact_layout_block::block_factory);
    registry.flex = flex;
    exact_layout_grid::register_grid(&mut registry);
    registry.table = registry.grid;
    exact_layout_columns::register_columns(&mut registry);
    registry.register_measured_leaves();
    let (mut tree, mut all) = (SimpleTree::default(), vec![]);
    insert(&mut tree, None, root, &mut all);
    (
        LayoutReleases::default().into_job(1, 1, tree, registry),
        all,
    )
}

/// Lays `root` out after the edit. The boxes in it in tree order, and how often hosts were asked.
/// None if no solver lays such boxes out.
fn lay(
    job: &mut LayoutSession,
    root: NodeKey,
    edit: impl FnOnce(&mut LayoutSession),
) -> Option<(Vec<(NodeKey, Seen)>, u32)> {
    lay_in(320, job, root, edit)
}

fn lay_in(
    width: i32,
    job: &mut LayoutSession,
    root: NodeKey,
    edit: impl FnOnce(&mut LayoutSession),
) -> Option<(Vec<(NodeKey, Seen)>, u32)> {
    let before = MEASURED.get();
    job.begin_txn();
    edit(job);
    let solver = job.tree().style(root).display.child_solver();
    let slices = LayoutCheckpoints::default();
    let roots = [(root, in_width(width), solver)];
    let mut task = job.txn_revalidate_roots(&roots, &slices);
    let result = slices.run_to_completion(task.as_mut(), &mut Budget::new(u32::MAX));
    drop(task);
    result.ok()?;
    while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
    let asked = MEASURED.get() - before;
    let (mut found, mut placed) = (vec![], vec![]);
    let id = job.accepted_fragment(root)?;
    boxes(job, id, LayoutPoint::default(), &mut found, &mut placed);
    let range = |id| {
        job.arena()
            .with(id, |f| f.scroll.as_ref().map(|s| s.overflow))
    };
    let ranges = placed.iter().map(|&(_, id)| range(id));
    let seen = core::iter::zip(found, ranges)
        .map(|((key, at, size, (_, baselines)), range)| {
            (key, (at, size, range, [baselines.first, baselines.last]))
        })
        .collect();
    Some((seen, asked))
}

/// The boxes of a first layout of `root`, and how often hosts were asked.
fn seen(root: &Node, flex: SolverFactory) -> Option<(Vec<(NodeKey, Seen)>, u32)> {
    let (mut job, all) = job(root, flex);
    lay(&mut job, all[0], |_| ())
}

/// The layout for a width before is recorded late, but not after the layout of the edit.
#[test]
fn a_page_begins_to_read_a_text_after_a_resize() {
    let low = text(sized(LengthValue::Auto, px(20.)), -3);
    let root = node(style(Display::Block), vec![block(vec![]), low]);
    let mut row = flex(FlexDirection::Row);
    row.align_items = AlignItems::Baseline;
    for flex in FLEX_SOLVERS {
        let (mut job, all) = job(&root, flex);
        lay_in(320, &mut job, all[0], |_| ()).unwrap();
        lay_in(200, &mut job, all[0], |_| ()).unwrap();
        let edit = |job: &mut LayoutSession| job.txn_set_style(all[0], row.clone());
        lay_in(200, &mut job, all[0], edit).unwrap();
        let edit = |job: &mut LayoutSession| job.txn_set_style(all[1], padded(7.));
        lay_in(200, &mut job, all[0], edit).unwrap();
        let (recorded, _, _) = job.accepted_child_layout(all[2]).unwrap();
        let baseline = job.arena().with(recorded, |f| f.baselines.first);
        assert_eq!(baseline, Some(units(12)));
    }
}

/// A control, whose lines stay in its box.
struct Field(Words);

impl MeasureLeaf for Field {
    fn natural_block_is_final(&self) -> bool {
        true
    }
    fn measure(&self, known: [Option<LayoutUnit>; 2]) -> Result<LeafMetrics, LeafFailure> {
        self.0.measure(known)
    }
}

#[test]
fn a_box_that_scrolls_reads_a_text_that_takes_the_place_of_a_control() {
    let mut root = page();
    root.0.overflow = [Overflow::Auto; 2];
    let sources: [Rc<dyn MeasureLeaf>; 2] = [Rc::new(Words(-3)), Rc::new(Field(Words(-3)))];
    for flex in FLEX_SOLVERS {
        let (mut job, all) = job(&root, flex);
        for source in [0, 1, 0, 1] {
            let set = |job: &mut LayoutSession| {
                job.txn_set_leaf(all[TEXT], Some(sources[source].clone()));
            };
            let (boxes, _) = lay(&mut job, all[PAGE], set).unwrap();
            let is_unread = boxes[TEXT].1 .3[0].is_some_and(Baselines::is_unread);
            assert_eq!(is_unread, source == 1);
        }
    }
}

/// A text that is as high as its lines can keep the answer to an earlier question.
#[test]
fn every_solver_leaves_the_same_baselines_unknown() {
    use FlexDirection::{Column, Row};
    for direction in [Row, Column] {
        for width in [LengthValue::Auto, px(30.)] {
            for height in 1..64 {
                let low = low_text(|s| {
                    s.size = [width, px(height as f32)];
                    s.flex_basis = LengthValue::Keyword(SizeKeyword::Content);
                });
                let page = node(flex(direction), vec![low.clone(), low]);
                let [fast, general] = FLEX_SOLVERS.map(|flex| seen(&page, flex).unwrap().0);
                assert_eq!(fast, general, "{direction:?} {width:?} {height}");
            }
        }
    }
}

/// An item shrinks to the height of its lines, whatever heights it had without a question.
#[test]
fn a_text_that_shrinks_is_asked_for_the_height_of_its_lines() {
    let column = |height: f32| BoxStyle {
        size: [px(100.), px(height)],
        ..flex(FlexDirection::Column)
    };
    for words in [-1, -3] {
        let mut low = sized(px(100.), px(60.));
        low.padding = [px(1.); 4];
        let items = vec![text(low.clone(), words), text(low, words)];
        let edits: Vec<_> = [200., 10., 50., 200., 90., 10.]
            .map(|height| Edit::Style(0, column(height)))
            .into();
        assert_fresh(node(column(130.), items), &edits);
    }
}

/// Lanes take the baseline of one of their items for their own, so they read each of them.
#[test]
fn lanes_have_the_same_baselines_alone_as_in_a_row_aligned_by_them() {
    let mut columns = grid(Display::GridLanes, 2);
    columns.size[0] = px(300.);
    let mut row = flex(FlexDirection::Row);
    row.align_items = AlignItems::Baseline;
    for flex in FLEX_SOLVERS {
        for heights in [[10., 60.], [60., 10.]] {
            let items = heights.map(|height| text(sized(px(30.), px(height)), -3));
            let lanes = node(columns.clone(), items.into());
            let alone = seen(&lanes, flex).unwrap().0;
            let in_a_row = seen(&node(row.clone(), vec![lanes]), flex).unwrap().0;
            assert_eq!(alone[0].1 .3, in_a_row[1].1 .3, "{heights:?}");
        }
    }
}

#[test]
fn a_text_is_no_longer_read_once_its_reader_is_removed() {
    let mut root = page();
    root.0.overflow = [Overflow::Auto; 2];
    for flex in FLEX_SOLVERS {
        let laid_out = |before: bool| {
            let (mut job, all) = job(&root, flex);
            if before {
                assert!(lay(&mut job, all[PAGE], |_| ()).unwrap().1 > 0);
            }
            let remove = |job: &mut LayoutSession| {
                job.txn_remove_begin(all[PAGE]);
                while !job.txn_remove_step() {}
            };
            lay(&mut job, all[AROUND], remove).unwrap()
        };
        let fresh = laid_out(false);
        assert_eq!(fresh.1, 0);
        assert_eq!(laid_out(true).0, fresh.0);
    }
}

pub const FLEX_SOLVERS: [SolverFactory; 2] = [
    exact_layout_flex::flex_factory,
    exact_layout_flex::general_flex_factory,
];

/// A page has the same boxes in a row that aligns it by its baseline as in one that does not. In the
/// first every text is asked, so a solver that reads more of a box, and is not named in
/// `leaf/unread.rs`, fails this. Returns how many questions were left out, or None if no solver lays
/// the page out.
#[track_caller]
pub fn assert_nothing_unread_shows(mut page: Node, flex_solver: SolverFactory) -> Option<u32> {
    page.0.position = Position::Relative;
    let in_a_row = |align| {
        let mut row = flex(FlexDirection::Row);
        row.align_items = align;
        node(row, vec![page.clone()])
    };
    let (unread, few) = seen(&in_a_row(AlignItems::Start), flex_solver)?;
    let (read, many) = seen(&in_a_row(AlignItems::Baseline), flex_solver)?;
    assert_eq!(unread.len(), read.len());
    for ((key, mut unread), (_, mut read)) in unread.into_iter().zip(read).skip(1) {
        for (unread, read) in core::iter::zip(&mut unread.3, &mut read.3) {
            if unread.is_some_and(Baselines::is_unread) {
                (*unread, *read) = (None, None);
            }
        }
        assert_eq!(unread, read, "{key:?}");
    }
    Some(many.saturating_sub(few))
}

#[test]
fn a_text_that_is_not_asked_leaves_every_box_in_its_place() {
    let mut page = page();
    page.0.size[0] = px(300.);
    for flex in FLEX_SOLVERS {
        assert!(assert_nothing_unread_shows(page.clone(), flex).unwrap() > 0);
    }
}

/// Columns that fill in order are as high as the lines in them reach.
#[test]
fn columns_without_a_height_read_how_far_the_lines_of_a_text_reach() {
    let mut columns = sized(px(200.), LengthValue::Auto);
    columns.column_style_mut().count = core::num::NonZeroU16::new(2);
    columns.column_style_mut().fill = ColumnFill::Auto;
    let page = block(vec![node(
        columns,
        vec![low_text(|_| {}), low_text(|_| {})],
    )]);
    for flex in FLEX_SOLVERS {
        assert_nothing_unread_shows(page.clone(), flex).unwrap();
    }
}

/// The columns of a vertical grid go down the page, so `justify-*` aligns the lines of a text in one.
#[test]
fn a_vertical_grid_aligns_the_texts_of_a_column_by_their_baselines() {
    let baseline = GridAlignment::Standard(AlignSelf::Baseline);
    for by_items in [true, false] {
        let mut columns = grid(Display::Grid, 1);
        columns.writing.mode = WritingMode::VerticalRl;
        columns.size = [px(300.), px(200.)];
        let mut own = sized(px(30.), px(10.));
        if by_items {
            columns.grid_container.justify_items = baseline;
        } else {
            own.grid_item.justify_self = baseline;
        }
        let mut high = own.clone();
        high.size[1] = LengthValue::Auto;
        high.margin[0] = px(25.);
        let page = node(columns, vec![text(own, -3), text(high, -3)]);
        for flex in FLEX_SOLVERS {
            assert_nothing_unread_shows(page.clone(), flex).unwrap();
        }
    }
}

/// Every keyword of the type. A new one does not compile until it is listed.
macro_rules! every {
    ($keywords:ident: $($keyword:ident)+) => {{
        let _listed = |keyword| match keyword {
            $($keywords::$keyword => ()),+
        };
        [$($keywords::$keyword),+]
    }};
}

fn plain(display: Display) -> BoxStyle {
    match display {
        Display::Grid | Display::GridLanes => grid(display, 2),
        _ => style(display),
    }
}

/// Boxes that differ from plain ones in one keyword that could make a box read its content.
fn kinds(display: Display) -> Vec<BoxStyle> {
    let plain = plain(display);
    let mut kinds = vec![plain.clone()];
    let mut add = |edit: &dyn Fn(&mut BoxStyle)| kinds.push(changed(plain.clone(), edit));
    for overflow in every!(Overflow: Visible Hidden Clip Scroll Auto) {
        for axes in [[overflow; 2], [Overflow::Clip, overflow]] {
            add(&|s| s.overflow = axes);
        }
    }
    for position in every!(Position: Static Relative Absolute Fixed Sticky) {
        add(&|s| s.position = position);
    }
    for align in every!(AlignItems: Normal Stretch Start End FlexStart FlexEnd Center Baseline
        LastBaseline SafeCenter SafeEnd SafeFlexStart SafeFlexEnd)
    {
        add(&|s| s.align_items = align);
    }
    for align in every!(AlignSelf: Auto Normal Stretch Start End FlexStart FlexEnd Center Baseline
        LastBaseline SafeCenter SafeEnd SafeFlexStart SafeFlexEnd)
    {
        add(&|s| s.align_self = align);
        if display == Display::Grid {
            let align = GridAlignment::Standard(align);
            add(&|s| s.grid_container.align_items = align);
            add(&|s| s.grid_container.justify_items = align);
            add(&|s| s.grid_item.align_self = align);
            add(&|s| s.grid_item.justify_self = align);
        }
    }
    for align in every!(AlignContent: Normal Stretch Start End FlexStart FlexEnd Center
        SpaceBetween SpaceAround SpaceEvenly Baseline LastBaseline SafeCenter SafeEnd SafeFlexStart
        SafeFlexEnd UnsafeCenter UnsafeEnd UnsafeFlexEnd)
    {
        add(&|s| s.align_content = align);
    }
    for float in every!(FloatSide: None Left Right InlineStart InlineEnd) {
        add(&|s| s.float = float);
    }
    for direction in every!(FlexDirection: Row RowReverse Column ColumnReverse) {
        add(&|s| s.flex_direction = direction);
    }
    for wrap in every!(FlexWrap: Nowrap Wrap WrapReverse Balance BalanceReverse) {
        add(&|s| s.flex_wrap = wrap);
    }
    for part in every!(BoxPart: RenderedLegend VirtualRow TableCaption TableRow TableHead TableBody
        TableFoot TableCell NestedTable)
    {
        add(&|s| s.part = Some(part));
    }
    for height in [LengthValue::Auto, px(25.)] {
        add(&|s| {
            s.column_style_mut().count = core::num::NonZeroU16::new(2);
            s.size[1] = height;
        });
    }
    add(&|s| {
        s.flex_basis = px(0.);
        s.min_size[1] = px(0.);
    });
    kinds
}

/// Every such box, and every such text, meets a box of each main display type around it and inside
/// it.
#[test]
fn no_keyword_makes_a_box_read_a_text_that_was_not_asked() {
    let displays = every!(Display: Inline None Block FlowRoot InlineBlock Flex InlineFlex Grid
        InlineGrid GridLanes InlineGridLanes Table TableRow TableCell Contents);
    let main = [
        Display::Block,
        Display::Flex,
        Display::Grid,
        Display::GridLanes,
    ];
    let kinds: Vec<_> = main[..3]
        .iter()
        .flat_map(|&display| kinds(display))
        .chain(displays.map(plain))
        .collect();
    let (mut tried, mut pages, mut left_out) = (0, 0, 0);
    let mut check = |around: &BoxStyle, inner: &BoxStyle, text: &BoxStyle| {
        let mut page = page();
        page.0.size[0] = px(300.);
        if tried / 2 % 2 == 0 {
            page.0.overflow = [Overflow::Auto; 2];
        }
        let around_box = &mut page.2[0];
        around_box.0 = around.clone();
        around_box.2[0].0 = inner.clone();
        // A lone item has nothing to share its baseline with, and lanes choose one of several.
        let beside = |item: &BoxStyle| {
            let mut s = sized(px(10.), LengthValue::Auto);
            s.display = item.display;
            s.align_self = item.align_self;
            s.grid_item = item.grid_item.clone();
            super::text(s, -3)
        };
        around_box.2.push(beside(inner));
        around_box.2[0].2.insert(0, beside(text));
        around_box.2[0].2[1].0 = BoxStyle {
            leaf_sizing: LeafSizing::BlockText,
            size: [px(30.), px(10.)],
            margin: [px(5.), px(0.), px(0.), px(0.)],
            ..text.clone()
        };
        tried += 1;
        if let Some(n) = assert_nothing_unread_shows(page, FLEX_SOLVERS[tried % 2]) {
            pages += 1;
            left_out += u32::from(n > 0);
        }
    };
    let block = style(Display::Block);
    for plain in main.map(plain) {
        for kind in &kinds {
            check(kind, &plain, &block);
            check(&plain, kind, &block);
            check(&block, &plain, kind);
        }
    }
    assert!(
        pages > 1_000 && left_out > pages / 10,
        "{left_out} of {pages}"
    );
}

/// A text far down a page is as far from the top as one that a reversed list has far above it.
#[test]
fn a_baseline_in_a_page_of_sixteen_million_points_is_known_or_not() {
    let far = |n: i32| changed(style(Display::Block), |s| s.min_size[1] = px(n as f32));
    for flex_solver in FLEX_SOLVERS {
        for height in [1_000_000, 9_000_000, 16_000_000] {
            let mut list = flex(FlexDirection::ColumnReverse);
            list.size[1] = px(100.);
            list.overflow = [Overflow::Auto; 2];
            let known = changed(style(Display::Block), |s| s.flex_shrink = 0.);
            let rest = changed(far(height), |s| s.flex_shrink = 0.);
            let reversed = node(list, vec![node(rest, vec![]), text(known, -1)]);
            let down = node(
                style(Display::Block),
                vec![node(far(height), vec![]), low_text(|_| {})],
            );
            let aligned = changed(flex(FlexDirection::Row), |s| {
                s.align_items = AlignItems::Baseline
            });
            let row = node(aligned, vec![reversed, text(sized(px(30.), px(20.)), -1)]);
            let root = node(style(Display::Block), vec![row, down]);
            let (mut job, all) = job(&root, flex_solver);
            let (boxes, _) = lay(&mut job, all[0], |_| ()).unwrap();
            let of = |at: usize| boxes.iter().find(|found| found.0 == all[at]).unwrap().1;
            // The box of a scroll container holds its baselines (CSS Align 3 §9.1), so the list has
            // its top edge on the baseline of the text beside it.
            let (at, _, _, baselines) = of(2);
            assert_eq!(
                (baselines[0], at.y),
                (Some(units(0)), units(12)),
                "{height}"
            );
            let not_asked = of(6).3[0];
            assert_eq!(not_asked.map(Baselines::is_unread), Some(true), "{height}");
        }
    }
}
