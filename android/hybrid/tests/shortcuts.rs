//! The keys that press a button reach the window with the button.
#![cfg(exact_native)]

mod wire;

use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

const PAGE: &str = r#"component App:
  state chord = "Mod+Shift+K ?"
  action change:
    chord = "Alt+ArrowLeft"
  action clear:
    chord = ""
  view:
    column:
      button "Search" testId="search" press=change aria-keyshortcuts=chord
      button "Save" testId="save" press=clear aria-keyshortcuts="Meta+S Control+Plus Space F5"
      button "Plain" testId="plain" press=clear
"#;

#[test]
fn a_button_brings_its_chords_and_a_change_replaces_them() {
    let plan = contract::compile(PAGE).unwrap();
    let mut session = Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let expect = |scene: &wire::Mirror, name: &str, expected: &[(u8, &str)]| {
        let chords = &scene.nodes[&scene.by_test_id(name).unwrap()].chords;
        let chords: Vec<_> = chords.iter().map(|(held, key)| (*held, &**key)).collect();
        assert_eq!(chords, expected, "{name}");
    };
    // Shift is 1, Control 2 and Alt 4. Android keeps its Meta key, so `Meta` is Control too.
    expect(&scene, "search", &[(3, "k"), (0, "?")]);
    expect(&scene, "save", &[(2, "s"), (2, "+"), (0, " "), (0, "f5")]);
    expect(&scene, "plain", &[]);
    for (press, expected) in [("search", &[(4, "arrowleft")][..]), ("save", &[])] {
        let button = scene.by_test_id(press).unwrap();
        let generation = scene.nodes[&button].generation;
        assert!(session.press(scene.revision, button, generation, 1));
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        expect(&scene, "search", expected);
    }
}
