//! What a `pinch(...)` clause reports to an app's `pinch` and `pinchrelease` actions.

use exact_motion::gesture::{
    GestureCommitKind, GestureProgramEvent, GestureRuntime, PinchCommit, PointerPhase,
    PointerSample,
};
use exact_motion::Engine;
use PointerPhase::{Cancel, Down, LostCapture, Move, Up};

struct Grid {
    engine: Engine,
    runtime: GestureRuntime,
    time: f64,
}

impl Grid {
    /// Two fingers rest 100 apart on node 5, around the point (200, 300).
    fn held(gesture: &str) -> Self {
        let mut engine = Engine::new();
        let mut runtime = GestureRuntime::new();
        runtime.register_dsl(5, gesture).unwrap();
        for (finger, x) in [(1, 150.0), (2, 250.0)] {
            let down = PointerSample::new(finger, Down, x, 300.0, 0.0);
            let events = runtime.step_down(down, &[5], &mut engine).unwrap();
            assert_eq!(reports(&events), []);
        }
        let time = 0.0;
        Self {
            engine,
            runtime,
            time,
        }
    }

    fn second(&mut self, phase: PointerPhase, x: f64) -> Vec<GestureCommitKind> {
        self.time += 0.016;
        let sample = PointerSample::new(2, phase, x, 300.0, self.time);
        reports(&self.runtime.step(sample, &mut self.engine).unwrap())
    }
}

fn pinch(scale: f64, x: f64) -> GestureCommitKind {
    let (y, ended) = (300.0, false);
    GestureCommitKind::Pinch(PinchCommit { scale, x, y, ended })
}

fn release(scale: f64, x: f64) -> GestureCommitKind {
    let (y, ended) = (300.0, true);
    GestureCommitKind::Pinch(PinchCommit { scale, x, y, ended })
}

/// The page keeps its layout, so a pinch reports to the app and presents nothing.
fn reports(events: &[GestureProgramEvent]) -> Vec<GestureCommitKind> {
    let report = |event: &GestureProgramEvent| match event {
        GestureProgramEvent::Commit(commit) => {
            assert!(commit.node == 5 && commit.is_valid());
            commit.kind.clone()
        }
        event => panic!("{event:?}"),
    };
    events.iter().map(report).collect()
}

#[test]
fn fingers_pinch_once_their_distance_has_changed_by_min_delta() {
    let mut grid = Grid::held("pinch(min-delta=0.05)");
    assert_eq!(grid.second(Move, 254.0), []);
    assert_eq!(grid.second(Move, 246.0), []);
    assert_eq!(grid.second(Move, 256.0), [pinch(1.06, 203.0)]);
    assert_eq!(grid.second(Move, 300.0), [pinch(1.5, 225.0)]);
    assert_eq!(grid.second(Up, 300.0), [release(1.5, 225.0)]);
}

#[test]
fn a_pinch_that_is_taken_away_ends_at_one() {
    for phase in [Cancel, LostCapture] {
        let mut grid = Grid::held("pinch(min-delta=0.05)");
        grid.second(Move, 300.0);
        assert_eq!(grid.second(phase, 300.0), [release(1.0, 225.0)]);
        let mut grid = Grid::held("pinch(min-delta=0.05)");
        assert_eq!(grid.second(phase, 254.0), []);
    }
    for detach in [GestureRuntime::cancel_node, GestureRuntime::detach_node] {
        let mut grid = Grid::held("tap(taps=2); pinch");
        grid.second(Move, 300.0);
        let events = detach(&mut grid.runtime, 5, &mut grid.engine);
        assert_eq!(reports(&events), [release(1.0, 225.0)]);
        let mut grid = Grid::held("tap(taps=2); pinch");
        let events = detach(&mut grid.runtime, 5, &mut grid.engine);
        assert_eq!(reports(&events), []);
    }
}

#[test]
fn one_finger_still_scrolls_a_scroller_that_pinches() {
    for (gesture, touch_action) in [
        ("pinch", "pan-x pan-y"),
        ("pinch(min-delta=0.05, scroll=block)", "none"),
        ("photo-transform(); pinch(min-delta=0)", "none"),
    ] {
        let mut runtime = GestureRuntime::new();
        runtime.register_dsl(5, gesture).unwrap();
        let css = runtime.touch_action_for_node(5).as_css();
        assert_eq!(css, touch_action, "{gesture}");
    }
}
