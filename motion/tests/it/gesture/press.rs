//! When a drag takes the press under it (`LLP 1215.003`).

use super::observe_val;
use exact_motion::gesture::{
    GestureProgramEvent, GestureRuntime, PointerPhase, PointerSample, PressClaim,
};
use exact_motion::{Engine, Property, Value};
use PointerPhase::{Cancel, Down, Move, Up};

struct Host {
    runtime: GestureRuntime,
    engine: Engine,
    press: PressClaim,
}

impl Host {
    /// Registers one gesture for each node, from node 1.
    fn new(gestures: &[&str]) -> Self {
        let (mut runtime, mut engine) = (GestureRuntime::new(), Engine::new());
        for (node, dsl) in (1..).zip(gestures) {
            for (property, value) in [
                (Property::Translate, Value::ZERO),
                (Property::Scale, Value::scalar(1.)),
                (Property::Height, Value::scalar(100.)),
            ] {
                observe_val(&mut engine, node, property, value, 0.);
            }
            runtime.register_dsl(node, dsl).unwrap();
        }
        Self {
            runtime,
            engine,
            press: PressClaim::default(),
        }
    }

    /// Moves `finger` on `node`, and says whether that takes the press.
    fn step(&mut self, finger: u32, node: u64, phase: PointerPhase, at: [f64; 2], t: f64) -> bool {
        let sample = PointerSample::new(finger, phase, at[0], at[1], t);
        let events = self
            .runtime
            .step_host(sample, &[node], &mut self.engine)
            .unwrap();
        self.press.step(&sample, &events, &self.runtime)
    }
}

/// Steps one finger down and to the right by the same distance.
fn diagonal(dsl: &str, steps: &[(PointerPhase, f64, f64)]) -> Vec<bool> {
    let mut host = Host::new(&[dsl]);
    let step = |&(phase, d, t): &_| host.step(1, 1, phase, [d, d], t);
    steps.iter().map(step).collect()
}

const DRAGS: [&str; 4] = [
    "detents(translate, 0, 120)",
    "height-drag(min=100, max=200, detents=100 200)",
    "photo-transform(min-scale=1, max-scale=3)",
    "pan",
];

#[test]
fn a_drag_takes_the_press_after_ten_points_and_a_swipe_leaves_it() {
    // 7 on each axis is 9.9 points and 7.1 is just over 10.
    let slow = [
        (Down, 0., 0.),
        (Move, 7., 1.),
        (Move, 7.1, 2.),
        (Move, 0., 3.),
        (Up, 0., 4.),
    ];
    let cancelled = [(Down, 0., 0.), (Move, 20., 1.), (Cancel, 20., 2.)];
    let wobble = [(Down, 0., 0.), (Move, 5., 1.), (Move, 6., 2.), (Up, 6., 3.)];
    for dsl in DRAGS {
        let taken = diagonal(dsl, &slow);
        assert_eq!(taken, [false, false, true, false, false], "{dsl}");
        assert_eq!(diagonal(dsl, &cancelled), [false, true, false], "{dsl}");
        assert_eq!(diagonal(dsl, &wobble), [false; 4], "{dsl}");
    }
    for dsl in ["swipe(both, knee=64)", "tap(taps=2)"] {
        assert_eq!(diagonal(dsl, &slow), [false; 5], "{dsl}");
    }
}

#[test]
fn a_short_flick_takes_the_press_when_it_settles_the_element_elsewhere() {
    let flick = [
        (Down, 0., 0.),
        (Move, 4., 0.001),
        (Move, 7., 0.002),
        (Up, 7., 0.002),
    ];
    for dsl in DRAGS {
        let settles = dsl.starts_with("detents");
        assert_eq!(
            diagonal(dsl, &flick),
            [false, false, false, settles],
            "{dsl}"
        );
    }
    assert_eq!(diagonal("swipe(both, knee=64)", &flick), [false; 4]);
}

/// Drags one finger sideways, and says whether each step takes the press or commits a swipe.
fn across(host: &mut Host, xs: &[f64]) -> Vec<(bool, bool)> {
    let start = host.runtime.arena().now() + 1.;
    let last = xs.len() - 1;
    let step = |(i, &x)| {
        let phase = match i {
            0 => Down,
            _ if i == last => Up,
            _ => Move,
        };
        let sample = PointerSample::new(1, phase, x, 0., start + i as f64);
        let events = host.runtime.step_host(sample, &[1], &mut host.engine);
        let events = events.unwrap();
        let commits = |e: &_| matches!(e, GestureProgramEvent::Commit(_));
        let taken = host.press.step(&sample, &events, &host.runtime);
        (taken, events.iter().any(commits))
    };
    xs.iter().enumerate().map(step).collect()
}

#[test]
fn a_swipe_that_cancels_at_its_knee_takes_the_press_there_and_decides_on_release() {
    const NONE: (bool, bool) = (false, false);
    const TAKES: (bool, bool) = (true, false);
    const COMMITS: (bool, bool) = (false, true);
    // The drag counts from its first sample past the slop, here at 10 on either side.
    for (dsl, side) in [
        ("swipe(both, knee=64, cancel-press=knee)", 1.),
        ("swipe(both, cancel-press=knee, commit=200)", -1.),
        ("swipe(left, knee=25%, cancel-press = knee)", -1.),
        ("swipe(cancel-press=knee, resistance=0.5)", 1.),
    ] {
        let run = |xs: &[f64]| {
            let mut host = Host::new(&[dsl]);
            host.runtime.measure(1, 256.);
            across(&mut host, &xs.iter().map(|x| x * side).collect::<Vec<_>>())
        };
        assert_eq!(run(&[0., 0.]), [NONE; 2], "{dsl}");
        assert_eq!(run(&[0., 10., 73., 20., 20.]), [NONE; 5], "{dsl}");
        let back = [NONE, NONE, TAKES, NONE, NONE];
        assert_eq!(run(&[0., 10., 74., 20., 20.]), back, "{dsl}");
        let released = [NONE, NONE, TAKES, COMMITS];
        assert_eq!(run(&[0., 10., 100., 100.]), released, "{dsl}");
    }
    // Without the option, or towards a side that cannot commit, the press stays.
    for dsl in ["swipe(left)", "swipe(left, cancel-press=knee)"] {
        let mut host = Host::new(&[dsl]);
        assert_eq!(across(&mut host, &[0., 10., 100., 100.]), [NONE; 4]);
    }
}

#[test]
fn a_swipe_that_catches_its_element_past_the_knee_takes_the_press_at_once() {
    let mut host = Host::new(&["swipe(both, commit=110, cancel-press=knee)"]);
    // The first swipe leaves it at 110, 110 past the place it was given.
    across(&mut host, &[0., 10., 100., 100.]);
    host.engine.advance(100.).unwrap();
    assert_eq!(across(&mut host, &[0., 0.]), [(false, false); 2]);
    let taken = across(&mut host, &[0., -10., -110., -110.]);
    assert_eq!(
        taken.iter().map(|t| t.0).collect::<Vec<_>>(),
        [false, true, false, false]
    );
}

#[test]
fn a_moved_photo_keeps_an_unsteady_tap() {
    let mut host = Host::new(&[DRAGS[2]]);
    let place = Value::new(50., 80.);
    observe_val(&mut host.engine, 1, Property::Translate, place, 0.);
    observe_val(&mut host.engine, 1, Property::Scale, Value::scalar(2.), 0.);
    for (phase, x, t) in [(Down, 0., 0.), (Move, 6., 1.), (Move, 6., 2.), (Up, 6., 3.)] {
        assert!(!host.step(1, 1, phase, [x, 0.], t), "{phase:?} at {x}");
    }
}

#[test]
fn a_release_is_measured_from_where_the_drag_caught_the_element() {
    // The sheet is held at 40, away from both places where it can settle.
    let mut host = Host::new(&[DRAGS[0]]);
    let caught = Value::new(0., 40.);
    observe_val(&mut host.engine, 1, Property::Translate, caught, 0.);
    assert!(!host.step(1, 1, Down, [0., 0.], 0.));
    assert!(!host.step(1, 1, Move, [0., 6.], 1.));
    assert!(!host.step(1, 1, Move, [0., 6.], 2.));
    assert!(host.step(1, 1, Up, [0., 6.], 3.));
}

#[test]
fn each_finger_and_each_drag_is_measured_on_its_own() {
    // Two fingers move a photo, and the second one goes further.
    let mut host = Host::new(&[DRAGS[2]]);
    assert!(!host.step(1, 1, Down, [0., 0.], 0.));
    assert!(!host.step(1, 1, Move, [0., 6.], 0.1));
    assert!(!host.step(2, 1, Down, [200., 200.], 0.2));
    assert!(!host.step(2, 1, Move, [200., 206.], 0.3));
    assert!(host.step(2, 1, Move, [200., 211.], 0.4));
    assert!(!host.step(1, 1, Move, [0., 7.], 0.5));

    // A sheet follows only its first finger.
    let mut host = Host::new(&[DRAGS[0]]);
    assert!(!host.step(1, 1, Down, [0., 0.], 0.));
    assert!(!host.step(1, 1, Move, [0., 6.], 0.1));
    assert!(!host.step(2, 1, Down, [200., 200.], 0.2));
    assert!(!host.step(2, 1, Move, [200., 220.], 0.3));

    // A second sheet starts to move before a flick of the first one ends.
    let mut host = Host::new(&[DRAGS[0], DRAGS[0]]);
    assert!(!host.step(1, 1, Down, [0., 0.], 0.));
    assert!(!host.step(1, 1, Move, [0., 5.], 0.001));
    assert!(!host.step(2, 2, Down, [200., 200.], 0.001));
    assert!(!host.step(2, 2, Move, [200., 206.], 0.0015));
    assert!(!host.step(1, 1, Move, [0., 9.], 0.002));
    assert!(host.step(1, 1, Up, [0., 9.], 0.002));
}

#[test]
fn a_gesture_removed_during_its_drag_leaves_nothing_behind() {
    let mut host = Host::new(&[DRAGS[0], DRAGS[0]]);
    assert!(!host.step(1, 1, Down, [0., 0.], 0.));
    assert!(!host.step(1, 1, Move, [0., 6.], 0.1));
    assert!(!format!("{:?}", host.press).contains("caught: []"));
    host.runtime.detach_node(1, &mut host.engine);
    assert!(!host.step(1, 1, Cancel, [0., 6.], 0.2));
    assert!(!host.step(2, 2, Down, [0., 0.], 0.3));
    assert!(format!("{:?}", host.press).contains("caught: []"));
}
