//! Which texts a person can select, on Android's wire.
#![cfg(all(exact_native, exact_android_canvas))]

mod wire;

use exact_android::{FixedMeasure, Session, FLAG_SELECTABLE};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

const NOTES: &str = r#"component App:
  state body = "Copy this note"
  action append():
    body = body + " and this"
  view:
    column:
      text body user-select="text" testId="note"
      text "Plain" testId="plain"
      button "more" press=append testId="more"
"#;

fn boot(source: &str) -> Result<Session, String> {
    Session::boot(
        &contract::compile(source).unwrap().encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
}

#[test]
fn a_text_says_that_it_can_be_selected() {
    let mut session = boot(NOTES).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let selectable = |scene: &wire::Mirror, name: &str| {
        scene.nodes[&scene.by_test_id(name).unwrap()].flags & FLAG_SELECTABLE != 0
    };
    assert!(selectable(&scene, "note"));
    assert!(!selectable(&scene, "plain"));

    let more = scene.by_test_id("more").unwrap();
    assert!(session.press(scene.revision, more, scene.nodes[&more].generation, 0));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(selectable(&scene, "note"));
}

/// The canvas can only select in the lines that it lays out for one plain text.
#[test]
fn other_selections_are_refused() {
    for (view, accepted) in [
        (r#"text "One" user-select="text" line-clamp=2"#, true),
        (r#"text "One" user-select="none""#, true),
        (r#"text "One" user-select="all""#, false),
        (
            r#"text "One" user-select="text" overflow-wrap="anywhere""#,
            false,
        ),
        ("column user-select=\"text\":\n      text \"One\"", false),
        (
            "text user-select=\"text\":\n      text \"One\" font-weight=700",
            false,
        ),
        (
            "button press=flip:\n      text \"One\" user-select=\"text\"",
            false,
        ),
    ] {
        let source = format!(
            "component App:\n  state on = false\n  action flip():\n    on = !on\n  view:\n    {view}\n"
        );
        assert_eq!(boot(&source).is_ok(), accepted, "{view}");
    }
}
