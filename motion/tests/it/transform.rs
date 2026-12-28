//! `transform` in keyframes against the matrices Chrome computes.

use exact_motion::engine::TransformTrack;
use exact_motion::{
    Animation, Animations, Direction, Easing, Engine, FillMode, Keyframes, StepPosition,
    Transitions,
};
use exact_svg_parse::TransformList;

/// One row per sample: the progress before easing, `getComputedStyle`'s
/// matrix and the keyframes, under `1s ease-out both`. The browser test in
/// `web/tests/keyframes-browser.test.mjs` measures the same rows again.
const CHROME: &str = include_str!("../fixtures/transform-chrome.tsv");

fn awning(body: &str) -> Animation {
    Animation {
        name: "k".into(),
        duration: 1.0,
        easing: Easing::EaseOut,
        fill: FillMode::Both,
        direction: Direction::Normal,
        keyframes: Keyframes::parse(body).unwrap(),
        ..Animation::default()
    }
}

/// The largest difference from Chrome over every row, once `edit` has changed
/// each list that the engine samples.
fn error(edit: impl Fn(&mut TransformList)) -> f64 {
    let mut worst = 0.0f64;
    for row in CHROME.lines() {
        let [at, matrix, body] = row.split('\t').collect::<Vec<_>>()[..] else {
            panic!("{row}")
        };
        let mut list = awning(body)
            .transform(at.parse().unwrap(), &TransformList::default())
            .unwrap();
        edit(&mut list);
        for (ours, chrome) in list.matrix().iter().zip(matrix.split(' ')) {
            worst = worst.max((f64::from(*ours) - chrome.parse::<f64>().unwrap()).abs());
        }
    }
    worst
}

#[test]
fn a_sampled_transform_is_chromes_matrix() {
    // Chrome prints six significant digits of values up to 41.
    let worst = error(|_| {});
    assert!(worst < 1e-3, "{worst}");
    // Seed: the functions applied in the reverse order.
    let seeded = error(|list| list.0.reverse());
    assert!(seeded > 1e-2, "{seeded}");
}

#[test]
fn stops_name_the_same_functions_or_none() {
    let rule =
        |to: &str| Keyframes::parse(&format!("0%{{transform:skewX(5deg)}}to{{transform:{to}}}"));
    for same in ["none", "skewX(0deg)"] {
        rule(same).unwrap();
    }
    for other in [
        "skewY(0deg)",
        "skew(1deg)",
        "scale(1)",
        "skewX(1deg) scale(1)",
    ] {
        let error = rule(other).unwrap_err().to_string();
        assert!(
            error.contains("the same functions in the same order"),
            "{other}: {error}"
        );
    }
    assert!(rule("skewX(1e39deg)").is_err());
}

#[test]
fn a_later_transform_at_one_offset_wins_and_prints_once() {
    let css = Keyframes::parse("50%{transform:skewX(5deg);opacity:0}50%{transform:skewX(9deg)}")
        .unwrap()
        .css();
    assert_eq!(css, "50%{opacity:0;transform:skewX(9deg);}");
}

fn list(css: &str) -> TransformList {
    TransformList::parse(css).unwrap()
}

/// A clock whose first frame starts what waits, and a box with this `transition`.
fn stage(transition: &str, at: &str) -> (Engine, TransformTrack) {
    let mut engine = Engine::new();
    engine.set_start_on_frame(true, 0.0).unwrap();
    engine
        .set_transitions(1, Transitions::parse(transition).unwrap())
        .unwrap();
    (engine, TransformTrack::new(list(at)))
}

fn show(engine: &mut Engine, track: &mut TransformTrack, at: f64) -> [f32; 6] {
    engine.present_frame(at).unwrap();
    engine.advance(at).unwrap();
    track.present(engine);
    track.sample(engine, 1).matrix()
}

#[track_caller]
fn near(shown: [f32; 6], css: &str) {
    let expected = list(css).matrix();
    let close = |(a, b): (&f32, &f32)| (a - b).abs() < 1e-5;
    assert!(
        shown.iter().zip(&expected).all(close),
        "{shown:?}, not {css} {expected:?}"
    );
}

#[test]
fn a_transition_moves_the_arguments_and_shortens_its_way_back() {
    let (mut engine, mut track) = stage("transform 1s linear", "none");
    track.observe(&mut engine, 1, list("skewX(60deg) scaleY(2)"));
    // It waits for the first frame that shows it.
    near(show(&mut engine, &mut track, 5.0), "none");
    let half = show(&mut engine, &mut track, 5.5);
    near(half, "skewX(30deg) scaleY(1.5)");
    // Seed: the matrices blended, which leans further.
    let blended = list("skewX(60deg) scaleY(2)").matrix()[2] / 2.0;
    assert!((half[2] - blended).abs() > 0.5, "{half:?}");
    assert_eq!(track.next_change(&engine, 1), Some(5.5));
    // Halfway back takes half the time.
    track.observe(&mut engine, 1, list("none"));
    near(
        show(&mut engine, &mut track, 6.0),
        "skewX(30deg) scaleY(1.5)",
    );
    near(
        show(&mut engine, &mut track, 6.25),
        "skewX(15deg) scaleY(1.25)",
    );
    near(show(&mut engine, &mut track, 6.5), "none");
    assert_eq!(track.next_change(&engine, 1), None);
}

#[test]
fn a_transition_of_something_else_moves_the_list_at_once() {
    for (transition, waits) in [
        ("opacity 1s", false),
        ("none", false),
        ("transform 1s, all 0s", false),
        ("all 1s", true),
        ("transform 0s linear 2s", true),
    ] {
        let (mut engine, mut track) = stage(transition, "skewX(5deg)");
        track.observe(&mut engine, 1, list("skewX(9deg)"));
        let shown = show(&mut engine, &mut track, 1.0);
        near(shown, if waits { "skewX(5deg)" } else { "skewX(9deg)" });
        let next = track.next_change(&engine, 1);
        assert_eq!(next.is_some(), waits, "{transition}");
        // A delay needs no frames.
        assert_eq!(
            next == Some(3.0),
            transition.ends_with("2s"),
            "{transition}"
        );
    }
    let (mut engine, mut track) = stage("all 1s", "skewX(5deg)");
    engine.set_still(true);
    track.observe(&mut engine, 1, list("skewX(9deg)"));
    near(track.sample(&engine, 1).matrix(), "skewX(9deg)");
}

#[test]
fn a_transition_with_steps_waits_for_its_next_step() {
    let (mut engine, mut track) = stage("transform 4s steps(2) 1s", "none");
    track.observe(&mut engine, 1, list("skewX(60deg)"));
    // Only a frame can start it.
    assert_eq!(track.next_change(&engine, 1), Some(0.0));
    for (at, shown, next) in [
        (5.0, "none", Some(6.0)),
        (6.5, "none", Some(8.0)),
        (8.0, "skewX(30deg)", Some(10.0)),
        (10.0, "skewX(60deg)", None),
    ] {
        near(show(&mut engine, &mut track, at), shown);
        assert_eq!(track.next_change(&engine, 1), next, "{at}");
    }
}

#[test]
fn a_waiting_transition_needs_no_frames_of_the_keyframes_below_it() {
    let (mut engine, mut track) = stage("transform 1s linear 2s", "none");
    let endless = Animation {
        easing: Easing::Linear,
        iterations: f64::INFINITY,
        ..awning("to{transform:skewX(48deg)}")
    };
    engine
        .set_animations(1, &Animations(vec![endless]))
        .unwrap();
    track.observe(&mut engine, 1, list("skewX(60deg)"));
    near(show(&mut engine, &mut track, 5.0), "none");
    assert_eq!(track.next_change(&engine, 1), Some(7.0));
    // The keyframes show again once the transition is over.
    show(&mut engine, &mut track, 8.0);
    assert_eq!(track.next_change(&engine, 1), Some(8.0));
}

#[test]
fn keyframes_of_a_list_alone_keep_the_clock_running() {
    let (mut engine, mut track) = stage("none", "skewX(8deg)");
    let sway = |easing, iterations| {
        Animations(vec![Animation {
            easing,
            iterations,
            fill: FillMode::None,
            ..awning("to{transform:skewX(48deg)}")
        }])
    };
    track.observe(&mut engine, 1, list("skewX(8deg)"));
    engine
        .set_animations(1, &sway(Easing::Linear, 1.0))
        .unwrap();
    assert!(!engine.quiescent());
    near(show(&mut engine, &mut track, 2.0), "skewX(8deg)");
    near(show(&mut engine, &mut track, 2.5), "skewX(28deg)");
    assert_eq!(track.next_change(&engine, 1), Some(2.5));
    near(show(&mut engine, &mut track, 3.5), "skewX(8deg)");
    assert!(engine.quiescent() && track.next_change(&engine, 1).is_none());

    let steps = Easing::Steps {
        count: 4,
        position: StepPosition::JumpEnd,
    };
    let mut twice = sway(steps, 2.0);
    twice.0[0].name = "again".into();
    engine.set_animations(1, &twice).unwrap();
    near(show(&mut engine, &mut track, 10.0), "skewX(8deg)");
    // A step holds its value, so the host sleeps until the next one.
    assert_eq!(track.next_change(&engine, 1), Some(10.25));
    near(show(&mut engine, &mut track, 11.5), "skewX(28deg)");
}
