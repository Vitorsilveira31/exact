//! A grid of three 100 × 100 tiles to a row, 8 apart, in a page that scrolls.

use super::reorder::{commits, make_list};
use exact_motion::gesture::{
    GestureCommit, GestureCommitKind, PointerPhase, ReorderDropCommit, ReorderHandleDesc,
    ReorderListDesc, ReorderSession, ReorderStepAction,
};
use exact_motion::Engine;

const KEYS: [&str; 6] = ["a", "b", "c", "d", "e", "f"];
const PITCH: f64 = 108.;

struct Grid {
    engine: Engine,
    reorder: ReorderSession,
    now: f64,
}

impl Grid {
    fn new(keys: &[&str]) -> Self {
        let mut grid = Self {
            engine: Engine::new(),
            reorder: ReorderSession::new(),
            now: 0.,
        };
        grid.sync(keys, 0.);
        grid
    }

    fn sync(&mut self, keys: &[&str], scroll: f64) -> Vec<GestureCommit> {
        let (list, handles) = tiles(keys, scroll);
        let events = self
            .reorder
            .sync_lists(vec![list], handles, &mut self.engine, self.now);
        commits(&events)
    }

    fn step(&mut self, phase: PointerPhase, [x, y]: [f64; 2]) -> Vec<GestureCommit> {
        self.now += 0.01;
        // The handle of `b`.
        let (_, events) = (self.reorder).step_pointer_root(
            1,
            phase,
            x,
            y,
            self.now,
            &[201],
            8.,
            &mut self.engine,
        );
        commits(&events)
    }

    /// Takes `b` by its middle to a place `by` away.
    fn drag(&mut self, by: [f64; 2]) {
        self.step(PointerPhase::Down, B);
        self.step(PointerPhase::Move, [B[0] + by[0], B[1] + by[1]]);
    }

    fn settle(&mut self) -> Vec<GestureCommit> {
        self.now += 2.;
        commits(&self.reorder.advance(self.now, &mut self.engine))
    }

    fn shifts(&self, count: u64) -> Vec<[f64; 2]> {
        (100..100 + count)
            .map(|row| self.reorder.sibling_shift(row, &self.engine))
            .collect()
    }
}

/// The middle of `b` in the root. The grid starts at (10, 20).
const B: [f64; 2] = [10. + PITCH + 50., 70.];

fn tiles(keys: &[&str], scroll: f64) -> (ReorderListDesc, Vec<ReorderHandleDesc>) {
    let count = keys.len();
    let (mut list, handles) = make_list(
        10,
        "tiles",
        None,
        0.,
        0.,
        340.,
        180.,
        scroll,
        count,
        0..count,
        100.,
        100,
        200,
        keys,
    );
    list.content_extent = 600.;
    list.max_scroll_y = 420.;
    for (i, slot) in list.slots.iter_mut().enumerate() {
        slot.y = 20. + (i / 3) as f64 * PITCH;
        list.tiles.push([10. + (i % 3) as f64 * PITCH, 100.]);
    }
    (list, handles)
}

fn drop_before(before: Option<&str>) -> Vec<GestureCommit> {
    let drop = ReorderDropCommit {
        item_key: "b".into(),
        before_key: before.map(Into::into),
        from_list_id: "tiles".into(),
        to_list_id: "tiles".into(),
    };
    vec![GestureCommit {
        node: 10,
        kind: GestureCommitKind::ReorderDrop(Box::new(drop)),
    }]
}

#[test]
fn a_tile_drops_at_the_nearest_box() {
    // Each move is in tiles from `b`, the second of the first row.
    for (count, by, expected) in [
        (5, [-1., 0.], Some(Some("a"))),
        (5, [1., 0.], Some(Some("d"))),
        (5, [-1., 1.], Some(Some("e"))),
        (5, [0., 1.], Some(None)),
        // The short last row owns the space past its last tile.
        (5, [1., 1.], Some(None)),
        (6, [0., 1.], Some(Some("f"))),
        (6, [1., 1.], Some(None)),
        (6, [0., 9.], Some(Some("f"))),
        // Short of the midpoint by less than the band, and past it by less.
        (6, [0.48, 0.], None),
        (6, [0.52, 0.], None),
        (6, [0.56, 0.], Some(Some("d"))),
        (6, [0., 0.52], None),
        (6, [0., 0.56], Some(Some("f"))),
    ] {
        let mut grid = Grid::new(&KEYS[..count]);
        let by = by.map(|tiles| tiles * PITCH);
        grid.drag(by);
        let up = grid.step(PointerPhase::Up, [B[0] + by[0], B[1] + by[1]]);
        let expected = expected.map_or(vec![], drop_before);
        assert_eq!(up, expected, "{count} tiles, moved by {by:?}");
        assert_eq!(grid.settle(), [], "a drop is reported once");
    }
}

#[test]
fn each_tile_between_takes_the_next_box() {
    let mut grid = Grid::new(&KEYS);
    grid.drag([-PITCH, PITCH]);
    assert!(grid.reorder.has_grid());
    grid.settle();
    // `c` moves left, and `d` goes up to the end of the first row.
    let [still, left, up] = [[0., 0.], [-PITCH, 0.], [2. * PITCH, -PITCH]];
    assert_eq!(grid.shifts(6), [still, still, left, up, still, still]);

    let lifted = grid.reorder.lifted_visual(&grid.engine).unwrap();
    assert_eq!(lifted.origin_rect, [10. + PITCH, 20., 100., 100.]);
    assert_eq!([lifted.dx, lifted.dy], [-PITCH, PITCH]);

    // Back over its own box, the others return and a release changes nothing.
    grid.step(PointerPhase::Move, B);
    grid.settle();
    assert_eq!(grid.shifts(6), [still; 6]);
    assert_eq!(grid.step(PointerPhase::Up, B), []);
}

#[test]
fn reduced_motion_puts_the_others_in_place_at_once() {
    for (still, there) in [(true, true), (false, false)] {
        let mut grid = Grid::new(&KEYS);
        grid.engine.set_still(still);
        grid.drag([-PITCH, PITCH]);
        assert_eq!(grid.shifts(4)[3] == [2. * PITCH, -PITCH], there);
    }
}

#[test]
fn a_released_tile_waits_in_the_box_it_takes() {
    let mut grid = Grid::new(&KEYS);
    grid.drag([-PITCH + 20., PITCH - 15.]);
    grid.step(PointerPhase::Up, [B[0] - PITCH + 20., B[1] + PITCH - 15.]);
    grid.now += 0.4;
    grid.reorder.advance(grid.now, &mut grid.engine);
    let lifted = grid.reorder.lifted_visual(&grid.engine).unwrap();
    assert!((lifted.dx + PITCH).abs() < 1., "{lifted:?}");
    assert!((lifted.dy - PITCH).abs() < 1., "{lifted:?}");
    // The new order puts it there, and nothing is left to move.
    grid.sync(&["a", "c", "d", "b", "e", "f"], 0.);
    grid.settle();
    assert!(!grid.reorder.is_active());
    assert_eq!(grid.shifts(6), [[0.; 2]; 6]);
}

#[test]
fn a_cancelled_or_deleted_tile_drops_nowhere() {
    for exit in ["cancel", "deleted", "resized"] {
        let mut grid = Grid::new(&KEYS);
        let to = [B[0] - PITCH, B[1] + PITCH];
        grid.drag([-PITCH, PITCH]);
        let mut dropped = match exit {
            "cancel" => grid.step(PointerPhase::Cancel, to),
            "deleted" => grid.sync(&["a", "c", "d", "e", "f"], 0.),
            _ => {
                let (mut list, handles) = tiles(&KEYS, 0.);
                // The boxes cannot be exchanged when one has another size.
                list.tiles[4][1] = 60.;
                let events =
                    (grid.reorder).sync_lists(vec![list], handles, &mut grid.engine, grid.now);
                commits(&events)
            }
        };
        dropped.extend(grid.step(PointerPhase::Up, to));
        dropped.extend(grid.settle());
        assert_eq!(dropped, [], "{exit}");
        assert_eq!(grid.shifts(6), [[0.; 2]; 6], "{exit}");
        assert!(!grid.reorder.is_active(), "{exit}");
    }
}

#[test]
fn the_page_scrolls_under_a_tile_at_its_edge() {
    let mut grid = Grid::new(&KEYS);
    grid.drag([0., 100.]);
    let hint = grid
        .reorder
        .autoscroll_hint()
        .expect("near the bottom edge");
    assert_eq!(hint.list_node, 10);
    assert!(hint.velocity_dp_s > 0.);
    // The finger rests while the second row comes up to it, and then passes it.
    grid.reorder
        .step_scroll(10, 60., grid.now, &mut grid.engine);
    grid.settle();
    let up = grid.step(PointerPhase::Up, [B[0], B[1] + 100.]);
    assert_eq!(up, drop_before(Some("f")));
}

#[test]
fn a_screen_reader_moves_a_tile_one_place_along_the_order() {
    // The handles of the first, second and last tile, and where each can go.
    for (handle, can) in [
        (200, [false, true]),
        (201, [true, true]),
        (205, [true, false]),
    ] {
        let actions = Grid::new(&KEYS).reorder.available_actions(handle);
        assert_eq!([actions.can_move_up, actions.can_move_down], can);
    }
    for (action, before) in [
        (ReorderStepAction::MoveUp, "a"),
        (ReorderStepAction::MoveDown, "d"),
    ] {
        let mut grid = Grid::new(&KEYS);
        let event = (grid.reorder).step_action(201, action, 0.1, &mut grid.engine);
        assert_eq!(commits(&Vec::from_iter(event)), drop_before(Some(before)));
    }
}
