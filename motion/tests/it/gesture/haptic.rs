//! Which crossings of a swipe's knee play a cue.

use super::observe_val;
use exact_motion::gesture::{
    GestureCommitKind, GestureProgramEvent, GestureRuntime, HapticKind, PointerPhase, PointerSample,
};
use exact_motion::{Engine, Property, Value};

/// Everything that a drag does, written as its line in the table.
fn replay(line: &str, knee: &str) -> String {
    let mut words = line.split(' ');
    let (side, mut choice) = (words.next().unwrap(), words.next().unwrap());
    let mut shown = format!("{side} {choice}");
    let swipe = |choice: &str| match choice {
        // The choice of a swipe that names none.
        "outward" if knee == "64" => format!("swipe({side}, knee={knee})"),
        _ => format!("swipe({side}, haptic={choice}, knee={knee})"),
    };
    let (mut engine, mut runtime) = (Engine::new(), GestureRuntime::new());
    observe_val(&mut engine, 41, Property::Translate, Value::ZERO, 0.0);
    runtime.register_dsl(41, &swipe(choice)).unwrap();
    runtime.measure(41, 256.0);
    let mut time = 0.0;
    let mut sample = |phase, x| {
        time += 0.1;
        PointerSample::new(1, phase, x, 0.0, time)
    };
    let down = sample(PointerPhase::Down, 0.0);
    runtime.step_down(down, &[41], &mut engine).unwrap();
    // The drag begins with the first sample past the slop and counts from there.
    let first = sample(PointerPhase::Move, 5.0);
    runtime.step(first, &mut engine).unwrap();
    let mut x = 5.0;
    for word in words {
        if let Some(next) = word.strip_prefix('=') {
            assert!(runtime.retune(41, &swipe(choice), &swipe(next)), "{line}");
            choice = next;
            shown += &format!(" {word}");
            continue;
        }
        let Ok(travel) = word.trim_end_matches(['!', '*']).parse::<f64>() else {
            break;
        };
        x = 5.0 + travel;
        let events = runtime.step(sample(PointerPhase::Move, x), &mut engine);
        shown += &format!(" {travel}");
        for event in events.unwrap() {
            if let GestureProgramEvent::Haptic(cue) = event {
                shown.push(match cue.kind {
                    HapticKind::ImpactLight => '!',
                    HapticKind::Commit => '*',
                    kind => panic!("{kind:?}"),
                });
            }
        }
    }
    let events = runtime.step(sample(PointerPhase::Up, x), &mut engine);
    let sent = events.unwrap().into_iter().find_map(|event| match event {
        GestureProgramEvent::Commit(commit) => Some(commit.kind),
        _ => None,
    });
    shown
        + match sent {
            Some(GestureCommitKind::SwipeRight) => " right",
            Some(GestureCommitKind::SwipeLeft) => " left",
            None => " none",
            Some(kind) => panic!("{kind:?}"),
        }
}

#[test]
fn a_swipe_plays_the_cues_it_chooses_and_changes_them_under_the_finger() {
    let table = include_str!("swipe-cues.txt");
    for line in table.lines().filter(|line| !line.starts_with('#')) {
        let own = line.strip_prefix("knee=").and_then(|l| l.split_once(' '));
        let (knees, line) =
            own.map_or((vec!["64", "25%"], line), |(knee, line)| (vec![knee], line));
        for knee in knees {
            assert_eq!(replay(line, knee), line, "knee={knee}");
        }
    }
}

#[test]
fn only_a_change_of_cues_keeps_the_registration() {
    let mut runtime = GestureRuntime::new();
    let kept = "tap(taps=2); swipe(both, knee=64, haptic=none); simultaneous(0, 1)";
    runtime.register_dsl(1, kept).unwrap();
    for (to, expected) in [
        (
            "tap(taps=2);swipe(both, haptic = both);simultaneous(0,1)",
            true,
        ),
        ("tap(taps=2); swipe(both); simultaneous(0, 1)", true),
        ("tap(taps=2); swipe(both, haptic=both)", false),
        (
            "tap(taps=2); swipe(both, knee=65); simultaneous(0, 1)",
            false,
        ),
        ("tap(taps=2); swipe(left); simultaneous(0, 1)", false),
        ("tap(taps=3); swipe(both); simultaneous(0, 1)", false),
        ("swipe(both, haptic=loud)", false),
        ("", false),
    ] {
        assert_eq!(runtime.retune(1, kept, to), expected, "{to}");
    }
}
