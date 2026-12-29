//! The records of a resize that an edit leaves waiting: it records only what the boxes around the
//! edited one asked.
use super::*;

const ROWS: usize = 40;

/// A page of rows, each a text in two blocks, and beside them a row of two texts.
fn page() -> Node {
    let words = |n| text(style(Display::Block), n);
    let mut rows: Vec<_> = (0..ROWS)
        .map(|n| block(vec![block(vec![words(1 + n as i32 % 5)])]))
        .collect();
    rows.push(row(vec![words(3), block(vec![words(2)])]));
    node(wide_column(300.), rows)
}

/// The same with a row at its end that the fast path declines.
fn declining() -> Node {
    let mut page = page();
    let reversed = BoxStyle {
        flex_wrap: FlexWrap::WrapReverse,
        ..flex(FlexDirection::Row)
    };
    let last = node(reversed, vec![text(style(Display::Block), 3)]);
    page.2.push(block(vec![block(vec![last])]));
    page
}

/// The text of a row.
fn line(row: usize) -> usize {
    3 + 3 * row
}

fn width(width: f32) -> Edit {
    Edit::Style(0, wide_column(width))
}

/// A change of a style, before which all that waits is recorded.
fn padded() -> Edit {
    let mut padded = style(Display::Block);
    padded.padding[0] = px(3.);
    Edit::Style(line(25) - 1, padded)
}

/// How many records wait after each edit.
fn waiting(edits: &[Edit]) -> Vec<usize> {
    waiting_in(&page(), edits)
}

fn waiting_in(page: &Node, edits: &[Edit]) -> Vec<usize> {
    let after = |n| {
        let (job, ..) = job_after(&in_width(320), page, &edits[..n], Lay::Edited);
        let state = job.state_text();
        assert!(state.contains("their owners []; owners of no fragment []"));
        state.lines().filter(|l| l.starts_with("waits")).count()
    };
    (1..=edits.len()).map(after).collect()
}

#[test]
fn an_edit_records_what_the_boxes_around_it_asked() {
    let edits = [
        width(280.),
        Edit::Text(line(4), 9),
        Edit::Text(line(4), 8),
        Edit::Text(line(30), 9),
        width(260.),
        Edit::Text(line(9), 7),
        padded(),
    ];
    assert_eq!(waiting(&edits), [123, 80, 80, 78, 123 + 78, 80, 0]);
    assert_fresh(page(), &edits);
    assert_kept(&page(), &edits);
}

/// A turn that is undone leaves what it recorded of the resize before it.
#[test]
fn an_undone_turn_leaves_the_rest_waiting() {
    let edits = [
        width(280.),
        Edit::Undone(vec![Edit::Text(line(4), 9)]),
        Edit::Text(line(20), 9),
        Edit::Undone(vec![Edit::Text(line(5), 9), width(200.)]),
        Edit::Undone(vec![width(200.), Edit::Text(line(6), 9)]),
        Edit::Undone(vec![width(200.)]),
        Edit::Text(line(7), 9),
        Edit::Undone(vec![Edit::Remove(line(8) - 1)]),
        Edit::Text(line(8), 9),
        width(260.),
        Edit::Text(line(8), 2),
    ];
    let waiting = waiting(&edits);
    assert_eq!(
        (&waiting[..3], waiting[9..].to_vec()),
        (&[123, 80, 78][..], vec![123, 80])
    );
    assert_fresh(page(), &edits);
}

/// However often a page is resized, the records of the last time wait, and beside them those that
/// an edit left before.
#[test]
fn resizes_after_an_edit_leave_no_more_than_two_lists_waiting() {
    let mut edits = vec![width(299.), Edit::Text(line(4), 9)];
    edits.extend((0..20).map(|n| width(298. - 2. * n as f32)));
    edits.push(Edit::Text(line(9), 7));
    let waiting = waiting(&edits);
    assert_eq!(waiting[2], 123 + 80);
    assert!(waiting[3..22].iter().all(|&n| n == 123), "{waiting:?}");
    assert_eq!(waiting[22], 80);
    assert_fresh(page(), &edits);
}

/// A box that comes, goes or moves has everything recorded first.
#[test]
fn a_changed_tree_has_nothing_waiting() {
    let word = line(4);
    for change in [
        Edit::Add(word - 1, sized(px(20.), px(30.))),
        Edit::Remove(line(9) - 1),
        Edit::Move(line(9) - 1, line(20) - 1, 0),
    ] {
        let edits = [
            width(280.),
            Edit::Text(word, 9),
            change,
            Edit::Text(line(30), 9),
            Edit::Text(word, 2),
            width(260.),
            Edit::Text(line(31), 9),
        ];
        let waiting = waiting(&edits);
        assert_eq!((waiting[1], &waiting[2..5]), (80, &[0; 3][..]));
        assert!(waiting[6] < waiting[5], "{waiting:?}");
        assert_fresh(page(), &edits);
    }
}

/// The edits of one turn, some of a box in another.
#[test]
fn a_turn_edits_several_rows_beside_waiting_records() {
    let several = |n| [2, 17, 35].map(|row| Edit::Text(line(row), n)).to_vec();
    let edits = [
        width(280.),
        Edit::AtOnce(several(9)),
        Edit::Together(several(3)),
        width(240.),
        width(260.),
        Edit::AtOnce(several(8)),
        padded(),
    ];
    assert_eq!(waiting(&edits), [123, 76, 76, 123 + 76, 123, 76, 0]);
    assert_fresh(page(), &edits);
    assert_kept(&page(), &edits);
}

/// The first turn after the first layout is a resize, so the root settles for it, some of its boxes
/// in frames. The resize hands one of them over, so the edit after it records all that waits.
#[test]
fn a_page_with_a_declined_box_settles_for_its_first_resize() {
    let edits = [
        width(280.),
        Edit::Text(line(4), 9),
        Edit::Text(line(ROWS) + 5, 9),
        width(260.),
        Edit::Text(line(9), 7),
    ];
    assert_eq!(waiting_in(&declining(), &edits), [126, 0, 0, 126, 0]);
    assert_fresh(declining(), &edits);
    assert_kept(&declining(), &edits);
}

/// Another root is laid out for the first time, settles and is edited, while records of the first
/// one wait. The fast path declines a box in it, so parts of it settle in frames.
#[test]
fn a_root_that_settles_leaves_the_records_of_another_waiting() {
    let words = |n| images::source(n);
    let new = |lines: &[(usize, i32)]| {
        let (mut tree, mut all) = (SimpleTree::default(), vec![]);
        insert(&mut tree, None, &page(), &mut all);
        let second = all.len();
        insert(&mut tree, None, &declining(), &mut all);
        for &(line, n) in lines {
            let epoch = tree.epoch(all[line]);
            tree.set_measured_leaf(all[line], epoch, words(n)).unwrap();
        }
        let mut registry =
            SolverRegistry::new(exact_layout_block::block_factory_with_measured_leaves);
        registry.flex = exact_layout_flex::flex_factory;
        registry.register_measured_leaves();
        (
            LayoutReleases::default().into_job(1, 1, tree, registry),
            all,
            second,
        )
    };
    let turn = |job: &mut LayoutSession, root: NodeKey, width, edit: Option<(NodeKey, i32)>| {
        job.begin_txn();
        if let Some(width) = width {
            job.txn_set_style(root, wide_column(width));
        }
        if let Some((node, n)) = edit {
            job.txn_set_leaf(node, words(n));
        }
        let (roots, slices) = (
            [(root, in_width(320), Solver::Flex)],
            LayoutCheckpoints::default(),
        );
        let mut task = job.txn_revalidate_roots(&roots, &slices);
        let done = slices.run_to_completion(task.as_mut(), &mut Budget::new(u32::MAX));
        drop(task);
        done.unwrap();
        while !job.commit_txn(&mut Budget::new(u32::MAX)) {}
        let accepted = job.accepted_fragment(root).unwrap();
        let (mut now, mut placed) = (vec![], vec![]);
        boxes(job, accepted, LayoutPoint::default(), &mut now, &mut placed);
        let waits = job
            .state_text()
            .lines()
            .filter(|l| l.starts_with("waits"))
            .count();
        (now, waits)
    };
    let (mut job, all, second) = new(&[]);
    turn(&mut job, all[0], None, None);
    job.settle();
    let waits = [
        turn(&mut job, all[0], Some(280.), None).1,
        turn(&mut job, all[0], None, Some((all[line(4)], 9))).1,
        turn(&mut job, all[second], None, None).1,
    ];
    job.settle();
    let other = turn(
        &mut job,
        all[second],
        None,
        Some((all[second + line(7)], 9)),
    );
    let last = turn(&mut job, all[0], None, Some((all[line(30)], 9)));
    assert_eq!((waits, other.1, last.1), ([123, 80, 80], 80, 78));
    let edits = [(line(4), 9), (line(30), 9), (second + line(7), 9)];
    let (mut fresh, same, _) = new(&edits);
    assert!(last.0 == turn(&mut fresh, same[0], Some(280.), None).0);
    assert!(other.0 == turn(&mut fresh, same[second], None, None).0);
}

/// A text that widens its column makes the cards beside it narrower. The edit asks those cards
/// again, and the records of what is in them wait.
#[test]
fn an_edit_asks_boxes_beside_it_whose_records_wait() {
    let mut columns = grid(Display::Grid, 2);
    columns.grid.columns = vec![GridTrackSize::Auto; 2];
    let words = |n| text(style(Display::Block), n);
    let card = |n| {
        block(vec![
            block(vec![words(n), block(vec![words(2)])]),
            words(n + 1),
        ])
    };
    let mut rows = page().2;
    // The boxes of the grid come after those of the rows.
    let first = line(ROWS) + 5;
    rows.push(node(columns, (1..5).map(card).collect()));
    let page = node(wide_column(300.), rows);
    for text in [first, first + 3, first + 8] {
        let edits = [
            width(280.),
            Edit::Text(text, 30),
            Edit::Text(text, 1),
            Edit::Text(line(3), 9),
            width(250.),
            Edit::Text(text, 12),
        ];
        let waiting = waiting_in(&page, &edits);
        assert!(waiting[1] < waiting[0] - 50 && waiting[2..4].iter().all(|&n| n > 90));
        assert_fresh(page.clone(), &edits);
    }
}

/// An edit widens a column, and the boxes beside it are asked again. Those whose records wait stand
/// as in a page so short that no record waits.
#[test]
fn a_box_beside_an_edit_costs_the_same_while_its_record_waits() {
    let mut columns = grid(Display::Grid, 2);
    columns.grid.columns = vec![GridTrackSize::Auto; 2];
    let words = |n| text(style(Display::Block), n);
    let nested = block(vec![row(vec![
        row(vec![words(1), block(vec![words(2)])]),
        words(2),
    ])]);
    let cells = vec![block(vec![words(2)]), row(vec![words(2)]), words(1)];
    for (beside, inside) in [(nested, 6), (node(columns.clone(), cells), 5)] {
        let after = |rows: usize| {
            let card = |n| block(vec![block(vec![words(n), words(1)])]);
            let inner = || block(vec![beside.clone()]);
            let cards = vec![card(3), inner(), card(3), block(vec![inner()])];
            let mut above = page().2;
            above.truncate(rows);
            let below = node(columns.clone(), cards);
            let page = node(wide_column(300.), vec![block(above), below]);
            // One box more is around the rows than in the other pages.
            let [far, widened] = [line(1) + 1, line(rows) + 2];
            // The first text beside it.
            let inside = widened + inside;
            let edits = [
                width(280.),
                Edit::Text(inside, 3),
                width(270.),
                Edit::Text(far, 5),
                Edit::Text(widened, 30),
            ];
            let [work, _] = assert_fresh(page.clone(), &edits);
            (waiting_in(&page, &edits)[3], work[5])
        };
        let [(waits, long), (none, short)] = [ROWS, 4].map(after);
        assert!(waits > 60 && none == 0, "{waits} {none}");
        assert_eq!(long, short);
    }
}

/// A box that the fast path leaves to the general solver has what it asked recorded first.
#[test]
fn a_general_layout_beside_an_edit_finds_the_records_that_waited() {
    let row = flex(FlexDirection::Row);
    let limited = |s: &BoxStyle, axis: usize, limit| {
        let mut s = s.clone();
        s.max_size[axis] = limit;
        s
    };
    let short = limited(&style(Display::Block), 1, px(25.));
    let mut centered = limited(&row, 0, LengthValue::Percent(0.6));
    centered.align_items = AlignItems::Center;
    let grows = BoxStyle {
        flex_grow: 1.,
        flex_basis: LengthValue::Percent(0.),
        ..row.clone()
    };
    let inner = node(row.clone(), vec![text(short, 6)]);
    let beside = node(
        grows,
        vec![node(row.clone(), vec![node(centered, vec![inner])])],
    );
    let mut rows = page().2;
    rows.push(node(row, vec![text(style(Display::Block), 6), beside]));
    let page = node(wide_column(300.), rows);
    let edited = line(ROWS) + 3;
    let edits = [
        width(250.),
        Edit::Text(line(1), 5),
        Edit::Text(edited, 1),
        Edit::Text(edited, 9),
        width(280.),
        Edit::Text(edited, 3),
    ];
    let waiting = waiting_in(&page, &edits);
    assert!(waiting[1..4].iter().all(|&n| n > 70), "{waiting:?}");
    assert_fresh(page, &edits);
}

/// A resize that gives the rows the same width again keeps their layouts, and takes what the resize
/// before recorded in them, also where an edit came between. An edit in a row then ends there.
#[test]
fn rows_that_the_next_resize_keeps_have_their_records() {
    let words = |n| text(style(Display::Block), n);
    let mut tall = style(Display::Block);
    tall.size[1] = px(400.);
    let mut rows = page().2;
    let mut boxes = vec![node(tall, vec![block(vec![words(2)])])];
    boxes.extend((0..9).map(words));
    rows.push(block(boxes));
    let page = node(wide_column(300.), rows);
    let mut indented = wide_column(260.);
    indented.padding[3] = px(10.);
    let work = |between: Edit| {
        let inside = Edit::Text(line(ROWS) + 5, 12);
        let edits = [
            width(260.),
            between,
            Edit::Style(0, indented.clone()),
            inside,
        ];
        let [work, _] = assert_fresh(page.clone(), &edits);
        assert_kept(&page, &edits);
        (waiting_in(&page, &edits)[1], work[4])
    };
    let [(some, after), (all, alone)] = [Edit::Text(line(4), 9), width(260.)].map(work);
    assert!(60 < some && some < all, "{some} {all}");
    assert_eq!(after, alone);
}

/// An area at its widest keeps its layout at other widths of the page. Its records then wait on from
/// one resize to the next, and an edit in it costs the same after any number of them.
#[test]
fn an_edit_in_a_kept_area_costs_the_same_after_several_resizes() {
    let words = |n| text(style(Display::Block), n);
    let area = |most: f32| {
        let mut area = style(Display::Block);
        area.size[1] = px(900.);
        area.max_size[0] = px(most);
        area
    };
    let wide = area(270.);
    // The wider the page, the narrower this is: 700 less the width of the page.
    let mut turned = area(400.);
    turned.margin[3] = LengthValue::Percent(2.);
    turned.margin[1] = px(-700.);
    let mut columns = grid(Display::Grid, 2);
    columns.grid.columns = vec![GridTrackSize::Auto; 2];
    // The rows of it are laid out twice.
    let cells = [20, 30].map(|n| row(vec![block(vec![words(n)]), words(n)]));
    let of = |width, areas: [BoxStyle; 2]| {
        let mut boxes: Vec<_> = areas.map(|area| node(area, vec![block(page().2)])).into();
        boxes.extend([block(page().2), node(columns.clone(), cells.to_vec())]);
        node(wide_column(width), boxes)
    };
    let in_area = |n: usize| line(6) + 2 + n * (line(ROWS) + 3);
    let widths = |widths: &[i32]| widths.iter().map(|&w| width(w as f32)).collect::<Vec<_>>();
    let work = |page: &Node, edits: &[Edit], inside: usize| {
        let edits = [edits, &[Edit::Text(in_area(inside), 9)]].concat();
        let waits = *waiting_in(page, &edits).last().unwrap();
        assert!(waits > 200, "{waits}");
        assert_fresh(page.clone(), &edits)[0].pop().unwrap()
    };

    let one = of(250., [wide, area(4000.)]);
    let mut indented = area(245.);
    indented.margin[3] = px(50.);
    let two = of(350., [indented, turned]);
    let both = [
        widths(&[290]),
        vec![Edit::Text(in_area(0), 4)],
        widths(&[289]),
    ]
    .concat();
    let after_one = [
        work(&one, &widths(&[280]), 0),
        work(&two, &[&both[..], &widths(&[297])].concat(), 0),
    ];
    let kept = widths(&[280, 281, 282]);
    let beside = |n| vec![Edit::Text(in_area(2) - 1, n)];
    let undone = Edit::Undone(vec![Edit::Text(in_area(0), 9)]);
    let cases = [
        ("resizes", kept.clone()),
        (
            "an edit before",
            [widths(&[280]), beside(9), widths(&[281, 282, 283])].concat(),
        ),
        (
            "an edit between",
            [kept.clone(), beside(9), widths(&[283, 284, 285])].concat(),
        ),
        (
            "an edit undone",
            [&kept[..], &[undone.clone()], &widths(&[283])].concat(),
        ),
    ];
    for (name, edits) in cases {
        assert_eq!(work(&one, &edits, 0), after_one[0], "{name}");
        let all = [edits, vec![padded()]].concat();
        assert_fresh(one.clone(), &all);
    }
    // What the undone edit recorded does not wait any more.
    let then = |between: &[Edit]| {
        let after = [
            width(283.),
            padded(),
            Edit::Text(in_area(0) + 9, 9),
            Edit::Text(in_area(0), 9),
        ];
        let edits = [&kept[..], between, &after].concat();
        let work = assert_fresh(one.clone(), &edits)[0].clone();
        work[work.len() - 2..].to_vec()
    };
    assert_eq!(then(&[undone]), then(&[]));

    // The first area is new at its widest, and kept as the second one goes. The edit makes it
    // forget the first layout, which had that width.
    let cases = [
        ("another kept", [&both[..], &widths(&[297, 310])].concat()),
        (
            "one more in a turn",
            [&both[..], &[Edit::Together(widths(&[297, 298]))]].concat(),
        ),
    ];
    for (name, edits) in cases {
        assert_eq!(work(&two, &edits, 0), after_one[1], "{name}");
    }
}

/// After an edit beside a list at its widest, the second resize keeps what waits in the list too.
#[test]
fn an_edit_in_a_kept_list_costs_the_same_after_an_edit_beside_it() {
    let mut list = style(Display::Block);
    list.max_size[0] = px(270.);
    let page = node(
        wide_column(250.),
        vec![node(list, page().2), block(page().2)],
    );
    let beside = Edit::Text(line(ROWS + 7) + 3, 9);
    let after = |widths: &[i32]| {
        let later = widths.iter().map(|&n| width(n as f32));
        let mut edits = vec![width(280.), beside.clone()];
        edits.extend(later);
        edits.push(Edit::Text(line(6) + 1, 9));
        let waits = waiting_in(&page, &edits).pop().unwrap();
        (waits, assert_fresh(page.clone(), &edits)[0].pop().unwrap())
    };
    let once = after(&[281]);
    assert!(once.0 > 200, "{once:?}");
    assert_eq!(after(&[281, 282]), once);
    assert_eq!(after(&[281, 282, 283]), once);
}

/// Two boxes as wide as their texts: at one width a resize keeps the first and lays the second out,
/// and at the next it is the other way round. The records of a layout that is gone do not stay.
#[test]
fn a_resize_keeps_records_only_of_the_boxes_it_kept() {
    let words = |n| text(style(Display::Block), n);
    let mut badge = grid(Display::Grid, 1);
    badge.position = Position::Absolute;
    let mut fitted = flex(FlexDirection::Row);
    fitted.size[0] = LengthValue::Keyword(SizeKeyword::FitContent);
    let page = |root: fn(f32) -> BoxStyle, order: bool| {
        let mut boxes = vec![
            node(badge.clone(), vec![words(1)]),
            node(fitted.clone(), vec![words(1)]),
        ];
        if order {
            boxes.reverse();
        }
        node(root(100.), boxes)
    };
    let row = |width: f32| {
        let mut s = flex(FlexDirection::Row);
        s.size = [px(width), px(400.)];
        s.position = Position::Relative;
        s
    };
    let widths = [100., 180., 220., 260., 500., 900.];
    for order in [false, true] {
        for a in widths {
            for b in widths {
                for c in widths {
                    let to = |w| Edit::Style(0, row(w));
                    let edits = [
                        Edit::Text(2, 5),
                        Edit::Text(4, 6),
                        to(a),
                        to(b),
                        to(c),
                        Edit::Text(2, 2),
                        Edit::Text(4, 3),
                    ];
                    assert_fresh(page(row, order), &edits);
                }
            }
        }
    }
}

/// Of two resizes in a turn, the second keeps a box that the first laid out. What was asked below it
/// stays beside what waits from before the turn, until a resize lays the box out again.
#[test]
fn two_resizes_in_a_turn_keep_the_records_of_both() {
    let list = |most: f32| {
        let mut list = style(Display::Block);
        list.max_size[0] = px(most);
        node(list, page().2)
    };
    let page = node(wide_column(90.), vec![list(270.), list(100.)]);
    let inside = |at: usize| Edit::Text(line(6) + at, 9);
    let [first, second] = [1, 1 + line(ROWS) + 2].map(inside);
    let work = |edits: &[Edit], last: &Edit| {
        let before = [150., 200., 210.].map(width);
        let edits = [&before[..], edits, &[last.clone()]].concat();
        assert_fresh(page.clone(), &edits)[0].pop().unwrap()
    };
    let turn = Edit::Together(vec![width(280.), width(290.)]);
    for last in [first, second] {
        let apart = work(&[width(280.), width(290.)], &last);
        assert_eq!(work(&[turn.clone()], &last), apart);
        let narrow = work(&[width(220.)], &last);
        assert_eq!(work(&[turn.clone(), width(220.)], &last), narrow);
    }
}
