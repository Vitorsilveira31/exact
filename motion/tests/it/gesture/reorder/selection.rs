//! A grip of a selected row lifts the other selected rows with it.

use super::*;

/// One list whose rows are written as `key:height`, with a star after the selected ones.
struct Lift {
    engine: Engine,
    reorder: ReorderSession,
    now: f64,
}

impl Lift {
    fn new(rows: &str) -> Self {
        let mut lift = Lift {
            engine: Engine::new(),
            reorder: ReorderSession::new(),
            now: 0.,
        };
        lift.sync(rows, 0., 0..usize::MAX);
        lift
    }

    /// Show the rows of `window` in a viewport of 100 points after a scroll by `scroll`.
    fn sync(&mut self, rows: &str, scroll: f64, window: std::ops::Range<usize>) -> Vec<String> {
        let mut y = 0.;
        let mut slots = Vec::new();
        for (index, row) in rows.split_whitespace().enumerate() {
            let selected = row.ends_with('*');
            let (key, height) = row.trim_end_matches('*').split_once(':').unwrap();
            let height: f64 = height.parse().unwrap();
            slots.push(ReorderSlot {
                row_node: node(key),
                logical_index: index,
                key: key.into(),
                y,
                height,
                selected,
            });
            y += height;
        }
        let total_count = slots.len();
        let slots: Vec<_> = (slots.into_iter())
            .filter(|s| window.contains(&s.logical_index))
            .collect();
        let handles = slots.iter().map(|s| ReorderHandleDesc {
            handle_node: s.row_node + 1000,
            row_node: s.row_node,
            list_node: 10,
            disabled: false,
        });
        let handles = handles.collect();
        let list = ReorderListDesc {
            list_node: 10,
            list_id: "rows".into(),
            group: None,
            document_x: 0.,
            top_clip: 0.,
            first_y: 0.,
            viewport_origin: [0., 0.],
            viewport_size: [320., 100.],
            scroll_y: scroll,
            max_scroll_y: (y - 100.).max(0.),
            content_extent: y,
            total_count,
            several: true,
            slots,
            ..Default::default()
        };
        let events = (self.reorder).sync_lists(vec![list], handles, &mut self.engine, self.now);
        drops(&events)
    }

    fn pointer(&mut self, phase: PointerPhase, y: f64, hit: &[u64]) -> Vec<String> {
        self.now += 0.05;
        let (_, events) =
            (self.reorder).step_pointer_root(1, phase, 20., y, self.now, hit, 8., &mut self.engine);
        drops(&events)
    }

    fn hold(&mut self, key: &str, y: f64, to: f64) {
        self.pointer(PointerPhase::Down, y, &[node(key) + 1000]);
        self.pointer(PointerPhase::Move, to, &[]);
        assert_eq!(self.reorder.phase(), ReorderPhase::Dragging);
    }

    fn rest(&mut self) {
        self.now += 5.;
        let _ = self.engine.advance(self.now);
        let _ = self.engine.frame();
    }

    /// Where each displaced row rests, and each row of the overlay that is not the held one.
    fn places(&mut self) -> (Vec<(String, f64)>, Vec<(String, f64)>) {
        self.rest();
        let mut rows = self.reorder.active_sibling_nodes();
        rows.retain(|&row| !self.reorder.is_row_hidden(row, &self.engine));
        let moved = rows.iter().map(|&row| {
            let y = self.reorder.sibling_offset(row, &self.engine).round();
            (key(row), y)
        });
        let moved = moved.filter(|(_, y)| *y != 0.).collect();
        let others = self.reorder.companions(&self.engine);
        let others = others.map(|(_, row, y)| (row.map_or("?".into(), key), y.round()));
        (moved, others.collect())
    }
}

fn node(key: &str) -> u64 {
    u64::from(key.as_bytes()[0])
}

fn key(node: u64) -> String {
    String::from(node as u8 as char)
}

fn drops(events: &[GestureProgramEvent]) -> Vec<String> {
    commits(events).iter().map(|c| c.format_payload()).collect()
}

fn at(rows: &[(&str, f64)]) -> Vec<(String, f64)> {
    rows.iter().map(|&(key, y)| (key.to_string(), y)).collect()
}

const ROWS: &str = "a:10 b:20* c:16 d:30* e:12 f:12";

#[test]
fn selected_rows_apart_make_one_gap_of_their_whole_height() {
    let mut lift = Lift::new(ROWS);
    // The gap opens where the held row was, and `c` makes room for `d` too.
    lift.hold("b", 20., 28.5);
    assert_eq!(lift.places(), (at(&[("c", 30.)]), at(&[("d", 20.)])));
    for (row, hidden) in [("a", false), ("b", true), ("c", false), ("d", true)] {
        let is_hidden = lift.reorder.is_row_hidden(node(row), &lift.engine);
        assert_eq!(is_hidden, hidden, "{row}");
    }
    lift.pointer(PointerPhase::Move, 6., &[]);
    let gap = (at(&[("a", 50.), ("c", 30.)]), at(&[("d", 20.)]));
    assert_eq!(lift.places(), gap);
    let drop = lift.pointer(PointerPhase::Up, 6., &[]);
    assert_eq!(drop, [r#"["b","a","rows","rows"]"#]);
    assert_eq!(lift.places(), gap);
    // The rows land where the overlay showed them.
    assert!(lift
        .sync("b:20* d:30* a:10 c:16 e:12 f:12", 0., 0..9)
        .is_empty());
    assert_eq!(lift.reorder.phase(), ReorderPhase::Settling);
    assert_eq!(lift.places(), (at(&[]), at(&[("d", 20.)])));
    lift.reorder.advance(lift.now, &mut lift.engine);
    assert_eq!(lift.reorder.phase(), ReorderPhase::Idle);
    assert_eq!(lift.reorder.companions(&lift.engine).count(), 0);
}

#[test]
fn the_held_row_keeps_its_place_among_the_lifted_ones() {
    let mut lift = Lift::new(ROWS);
    lift.hold("d", 60., 51.5);
    let gap = (at(&[("c", -20.)]), at(&[("b", -20.)]));
    assert_eq!(lift.places(), gap);
    lift.pointer(PointerPhase::Move, 110., &[]);
    let gap = (
        at(&[("c", -20.), ("e", -50.), ("f", -50.)]),
        at(&[("b", -20.)]),
    );
    assert_eq!(lift.places(), gap);
    assert_eq!(
        lift.pointer(PointerPhase::Up, 110., &[]),
        [r#"["d",null,"rows","rows"]"#]
    );
    let settled = lift.reorder.lifted_visual(&lift.engine).unwrap();
    // The gap starts at 50, and `b` is in front of `d` in it.
    assert_eq!(settled.origin_rect[1] + settled.dy, 46. + 50.);
    lift.rest();
    let settled = lift.reorder.lifted_visual(&lift.engine).unwrap();
    assert_eq!((settled.origin_rect[1] + settled.dy).round(), 70.);
}

#[test]
fn a_row_that_is_not_selected_moves_alone() {
    let mut lift = Lift::new(ROWS);
    lift.hold("c", 38., 80.);
    assert_eq!(lift.places().1, at(&[]));
    assert_eq!(
        lift.pointer(PointerPhase::Up, 80., &[]),
        [r#"["c","f","rows","rows"]"#]
    );
}

#[test]
fn a_selected_row_joins_the_lift_when_it_comes_into_view() {
    // Rows `A` to `Z` of 20 points, five of which are in view.
    let rows = |selected: &str| {
        let row = |c: u8| {
            let star = if selected.as_bytes().contains(&c) {
                "*"
            } else {
                ""
            };
            format!("{}:20{star}", c as char)
        };
        (b'A'..=b'Z').map(row).collect::<Vec<_>>().join(" ")
    };
    let mut lift = Lift::new("");
    // `A` is above the window and `N` below it. Both are mounted.
    lift.sync(&rows("AFN"), 80., 0..16);
    lift.hold("F", 30., 39.);
    assert_eq!(lift.places(), (at(&[]), at(&[])));
    // The gap has passed `K`, and `N` is still out of view.
    lift.sync(&rows("AFN"), 160., 4..20);
    let up = |keys: &str| -> Vec<_> { keys.chars().map(|c| (c.to_string(), -20.)).collect() };
    assert_eq!(lift.places(), (up("GHIJ"), at(&[])));
    // It comes into view: the rows in front of it make room for it as well.
    lift.sync(&rows("AFN"), 180., 4..20);
    let mut moved = up("GHIJK");
    moved.extend(at(&[("L", 20.), ("M", 20.)]));
    assert_eq!(lift.places(), (moved, at(&[("N", 20.)])));
    // It stays in the lift when it leaves the window.
    lift.sync(&rows("AFN"), 80., 2..10);
    assert_eq!(lift.places().1, at(&[("?", 20.)]));
    let (moved, _) = lift.places();
    assert_eq!(moved, at(&[("G", 20.), ("H", 20.), ("I", 20.), ("J", 20.)]));
    assert_eq!(
        lift.pointer(PointerPhase::Up, 39., &[]),
        [r#"["F","G","rows","rows"]"#]
    );
}

#[test]
fn a_row_that_is_deleted_or_deselected_leaves_the_lift() {
    for (before, rows) in [
        (ROWS, "a:10 b:20* c:16 e:12 f:12"),
        (ROWS, "a:10 b:20* c:16 d:30 e:12 f:12"),
        // The last row of the list.
        ("a:10 b:20* c:16 d:30*", "a:10 b:20* c:16"),
    ] {
        let mut lift = Lift::new(before);
        lift.hold("b", 20., 6.);
        assert!(lift.sync(rows, 0., 0..9).is_empty());
        assert_eq!(lift.places(), (at(&[("a", 20.)]), at(&[])), "{rows}");
        let drop = lift.pointer(PointerPhase::Up, 6., &[]);
        assert_eq!(drop, [r#"["b","a","rows","rows"]"#]);
    }
    // Without the held row there is nothing to drop.
    let mut lift = Lift::new(ROWS);
    lift.hold("b", 20., 6.);
    lift.sync("a:10 c:16 d:30* e:12 f:12", 0., 0..9);
    assert!(lift.pointer(PointerPhase::Up, 6., &[]).is_empty());
    assert_eq!(lift.places().0, at(&[]));
}

#[test]
fn a_cancelled_lift_returns_each_row_to_its_place() {
    let mut lift = Lift::new(ROWS);
    lift.hold("b", 20., 6.);
    lift.rest();
    lift.reorder.cancel(lift.now, &mut lift.engine);
    assert_eq!(lift.places(), (at(&[]), at(&[("d", 36.)])));
    assert!(lift.pointer(PointerPhase::Up, 6., &[]).is_empty());
}

#[test]
fn a_cancelled_lift_stays_until_its_last_row_is_back() {
    let mut lift = Lift::new("a:5 b:10* c:60 d:10*");
    // The held row moves by half a point, and `d` has 60 points to go.
    lift.hold("b", 10., 19.);
    lift.rest();
    lift.pointer(PointerPhase::Move, 10.5, &[]);
    lift.rest();
    lift.reorder.cancel(lift.now, &mut lift.engine);
    let mut way = 60.;
    while lift.reorder.phase() == ReorderPhase::Settling {
        way = 70. - lift.reorder.companions(&lift.engine).next().unwrap().2;
        lift.now += 1. / 120.;
        lift.reorder.advance(lift.now, &mut lift.engine);
    }
    assert_eq!(lift.reorder.phase(), ReorderPhase::Idle);
    assert!(way.abs() < 0.5, "{way}");
}

#[test]
fn a_drop_in_place_waits_for_the_rows_that_come_to_it() {
    let mut lift = Lift::new(ROWS);
    lift.hold("b", 20., 28.5);
    assert_eq!(
        lift.pointer(PointerPhase::Up, 28.5, &[]),
        [r#"["b","c","rows","rows"]"#]
    );
    // An update from before the drop has the rows where they were.
    lift.sync(ROWS, 0., 0..9);
    assert_eq!(lift.reorder.phase(), ReorderPhase::Holding);
    assert_eq!(lift.places(), (at(&[("c", 30.)]), at(&[("d", 20.)])));
    lift.sync("a:10 b:20* d:30* c:16 e:12 f:12", 0., 0..9);
    assert_eq!(lift.reorder.phase(), ReorderPhase::Settling);
}

#[test]
fn a_selected_row_out_of_view_can_follow_the_gap() {
    let rows = "a:20 b:20* c:20 d:20 e:20 f:20* g:20";
    let mut lift = Lift::new(rows);
    lift.hold("b", 30., 89.);
    // `f` is mounted below the window, so it neither joins nor closes up.
    let gap = (at(&[("c", -20.), ("d", -20.), ("e", -20.)]), at(&[]));
    assert_eq!(lift.places(), gap);
    assert_eq!(
        lift.pointer(PointerPhase::Up, 89., &[]),
        [r#"["b","f","rows","rows"]"#]
    );
    lift.rest();
    let settled = lift.reorder.lifted_visual(&lift.engine).unwrap();
    assert_eq!((settled.origin_rect[1] + settled.dy).round(), 80.);
    lift.sync("a:20 c:20 d:20 e:20 b:20* f:20* g:20", 0., 0..9);
    assert_eq!(lift.reorder.phase(), ReorderPhase::Settling);
}

#[test]
fn a_row_that_joins_keeps_the_place_chosen_with_the_keys() {
    let rows = "a:20 b:20* c:20 d:20 e:20 f:20* g:20 h:20 i:20* j:20";
    let mut lift = Lift::new(rows);
    let Lift {
        reorder, engine, ..
    } = &mut lift;
    reorder.key_begin(node("b") + 1000, 0., engine);
    for _ in 0..5 {
        reorder.key_step(ReorderKeyDir::Down, 0., engine);
    }
    // `f` joins, and `i` moves up into view in its place.
    lift.sync(rows, 40., 0..10);
    let drop = drops(&lift.reorder.key_drop(lift.now, &mut lift.engine));
    assert_eq!(drop, [r#"["b","j","rows","rows"]"#]);
}

#[test]
fn the_middle_of_a_run_lands_with_the_same_neighbours() {
    let mut lift = Lift::new("a:10 b:10* c:10* d:10* e:10 f:10");
    lift.hold("c", 25., 40.);
    assert_eq!(
        lift.pointer(PointerPhase::Up, 40., &[]),
        [r#"["c","f","rows","rows"]"#]
    );
    lift.sync("a:10 b:10* c:10* d:10* e:10 f:10", 0., 0..9);
    assert_eq!(lift.reorder.phase(), ReorderPhase::Holding);
    lift.sync("a:10 e:10 b:10* c:10* d:10* f:10", 0., 0..9);
    assert_eq!(lift.reorder.phase(), ReorderPhase::Settling);
}

#[test]
fn keys_and_actions_step_over_the_rows_that_move() {
    use ReorderStepAction::{MoveDown, MoveUp};
    let action = |rows: &str, key: &str, action| {
        let mut lift = Lift::new(rows);
        let event = (lift.reorder).step_action(node(key) + 1000, action, 0., &mut lift.engine);
        event.map(|event| drops(&[event]).remove(0))
    };
    let run = "a:10 b:10* c:10* d:10* e:10 f:10";
    let to = |key: &str| Some(format!(r#"["c",{key},"rows","rows"]"#));
    assert_eq!(action(run, "c", MoveUp), to(r#""a""#));
    assert_eq!(action(run, "c", MoveDown), to(r#""f""#));
    assert_eq!(action("a:1 b:1* c:1* d:1", "c", MoveDown), to("null"));
    assert_eq!(action("a:1* c:1* d:1", "c", MoveUp), None);
    assert_eq!(action("a:1 c:1* d:1*", "c", MoveDown), None);

    let mut lift = Lift::new(ROWS);
    let Lift {
        reorder, engine, ..
    } = &mut lift;
    reorder.key_begin(node("b") + 1000, 0., engine);
    reorder.key_step(ReorderKeyDir::Down, 0., engine);
    assert_eq!(reorder.key_position().unwrap()[1], 26.);
    let drop = drops(&reorder.key_drop(0., engine));
    assert_eq!(drop, [r#"["b","e","rows","rows"]"#]);
}

#[test]
fn a_list_that_takes_one_key_is_no_destination_for_several_rows() {
    for (several, selected, crosses) in [
        (true, true, true),
        (false, true, false),
        (false, false, true),
    ] {
        let mut engine = Engine::new();
        let mut reorder = ReorderSession::new();
        let list = |node, id, x, keys| {
            let keys: &[&str] = keys;
            let (rows, handles) = (node * 10, node * 100);
            make_list(
                node,
                id,
                Some("board"),
                x,
                0.,
                100.,
                100.,
                0.,
                2,
                0..2,
                20.,
                rows,
                handles,
                keys,
            )
        };
        let (mut left, handles) = list(10, "left", 0., &["a", "b"]);
        let (mut right, _) = list(11, "right", 100., &["x", "y"]);
        for slot in &mut left.slots {
            slot.selected = selected;
        }
        (left.several, right.several) = (true, several);
        reorder.sync_lists(vec![left, right], handles, &mut engine, 0.);
        let targets = reorder.available_actions(1000).target_lists;
        assert_eq!(!targets.is_empty(), crosses);
        reorder.step_pointer_root(
            1,
            PointerPhase::Down,
            50.,
            10.,
            0.,
            &[1000],
            8.,
            &mut engine,
        );
        for x in [80., 150.] {
            reorder.step_pointer_root(1, PointerPhase::Move, x, 6., 0.1, &[], 8., &mut engine);
        }
        let target = reorder.lifted_visual(&engine).unwrap().target_list_node;
        assert_eq!(target, if crosses { 11 } else { 10 });
        let _ = engine.advance(5.);
        let room = if selected { 40. } else { 20. };
        let x = reorder.sibling_offset(110, &engine).round();
        assert_eq!(x, if crosses { room } else { 0. });
    }
}
