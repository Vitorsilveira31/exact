//! A report names an action or axis a step set that no tick asked for, and what the
//! ticks asked for instead (LLP 1183.001 A10).
#![cfg(debug_assertions)]

use exact_game_core::*;
use exact_game_scenario::*;

/// The names the first two ticks read, and no later one does.
#[derive(Clone, Default, Data)]
struct Names {
    #[data(owned)]
    action: String,
    #[data(owned)]
    axis: String,
}

struct Reader;

impl Game for Reader {
    type Args = Names;
    fn registration() -> Registration {
        Registration::new()
    }
    fn setup(_: &mut World, _: &Names) {}
    fn tick(w: &mut World, input: &Input, names: &Names) {
        if w.tick().0 < 2 {
            let player = input.player(Player(0));
            let _ = (player.pressed(&names.action), player.axis(&names.axis));
        }
    }
}

fn run(action: &str, axis: &str) -> Report {
    let names = Names {
        action: action.into(),
        axis: axis.into(),
    };
    let start =
        Start::new(&names, 1, Identity::default()).player(PlayerStart::new(Player(0), &["right"]));
    Scenario::new("names", start)
        .step(Step::press(Player(0), "right"))
        .step(Step::axis(Player(0), "move", [1.0, 0.0]))
        .step(Step::advance(2))
        .step(Step::rollback(1))
        .step(Step::save_load())
        .step(Step::press(Player(0), "right"))
        .run::<Reader>()
}

#[test]
fn a_name_no_tick_asked_for_is_named_once_beside_what_was_asked_for() {
    let report = run("rigth", "mvoe");
    assert!(report.passed(), "a warning fails nothing: {report}");
    let [action, axis] = &report.warnings[..] else {
        panic!("{:?}", report.warnings)
    };
    for part in ["line 1 sets p0 action `right`", "for: p0 `rigth`."] {
        assert!(action.contains(part), "{action}");
    }
    for part in ["line 2 sets p0 axis `move`", "for: p0 `mvoe`."] {
        assert!(axis.contains(part), "{axis}");
    }
    assert!(report.to_string().contains(&format!("\nwarning: {action}")));
    assert!(!String::from_utf8(report.bytes())
        .unwrap()
        .contains("warning"));
}

/// The names were asked for only before the world was rolled back and its save loaded.
#[test]
fn names_that_match_warn_of_nothing_across_a_restore_and_a_load() {
    assert_eq!(run("right", "move").warnings, Vec::<String>::new());
}
