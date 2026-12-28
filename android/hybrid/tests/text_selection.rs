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
      text user-select="text" testId="runs":
        text "Read "
        text "the guide" font-weight=700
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
    assert!(selectable(&scene, "runs"));

    let more = scene.by_test_id("more").unwrap();
    assert!(session.press(scene.revision, more, scene.nodes[&more].generation, 0));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(selectable(&scene, "note"));
}

#[test]
fn other_selections_are_refused() {
    let runs = "text user-select=\"text\":\n      text \"One\" font-weight=700";
    for (view, accepted) in [
        (r#"text "One" user-select="text" line-clamp=2"#, true),
        (r#"text "One" user-select="none""#, true),
        (
            r#"text "One" user-select="text" overflow-wrap="anywhere""#,
            true,
        ),
        (
            r#"text "One" user-select="text" text-align="justify""#,
            true,
        ),
        #[cfg(exact_context_events)]
        (r#"text "One" user-select="text" contextmenu=flip"#, true),
        (runs, true),
        (
            &runs.replace("user-select", "overflow-wrap=\"anywhere\" user-select"),
            true,
        ),
        // A run cannot leave the selection of its paragraph, or have one of its own.
        (&format!("{runs} user-select=\"none\""), false),
        ("text:\n      text \"One\" user-select=\"text\"", false),
        (r#"text "One" user-select="all""#, false),
        ("column user-select=\"text\":\n      text \"One\"", true),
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

#[test]
fn a_group_marks_its_owner_and_exclusions() {
    let mut session = boot(
        r#"component App:
  view:
    column user-select="text" testId="owner":
      text "One" testId="one"
      row user-select="none" testId="omit":
        text "Two"
      text "Three" user-select="none" testId="skip"
"#,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let flags = |name: &str| scene.nodes[&scene.by_test_id(name).unwrap()].flags;
    assert_ne!(flags("owner") & FLAG_SELECTABLE, 0);
    for name in ["omit", "skip"] {
        assert_ne!(flags(name) & exact_android::FLAG_SELECTION_EXCLUDED, 0);
    }
    assert_eq!(flags("one") & FLAG_SELECTABLE, 0);
}

#[test]
fn a_selected_range_reaches_its_action_after_a_newer_scene() {
    const SELECTION_CHANGE: u32 = 44;
    let source = r#"component App:
  state report = "none"
  action moved(e: Selection):
    report = `${e.text} ${e.start} ${e.end} ${e.rects.length}`
  view:
    column:
      text user-select="text" selectionchange=moved testId="note":
        text "Read "
        text "the \u{1F642}" font-weight=700
      text report testId="report"
"#;
    let mut session = boot(source).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let note = scene.by_test_id("note").unwrap();
    let (shown, generation) = (scene.revision, scene.nodes[&note].generation);
    let mut send = |session: &mut Session, value: &str| {
        session.native_event(
            shown,
            note,
            generation,
            SELECTION_CHANGE,
            value.to_owned(),
            16,
        )
    };
    // The canvas still shows the first scene when it sends the later ranges.
    for (value, report) in [
        ("0 4 none change 20 30 40 20\nRead", "Read 0 4 1"),
        ("5 11 none change\nthe \u{1F642}", "the \u{1F642} 5 11 0"),
        ("0 0 none change\n", " 0 0 0"),
    ] {
        assert!(send(&mut session, value), "{value}");
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let text = &scene.nodes[&scene.by_test_id("report").unwrap()].text;
        assert_eq!(text, report);
    }
    assert!(!send(&mut session, "0 3 none change\nRead"), "other text");
}

#[test]
fn only_a_selectable_text_reports_its_selection() {
    for (view, accepted) in [
        (
            r#"text "One" user-select="text" selectionchange=moved"#,
            true,
        ),
        (r#"text "One" selectionchange=moved"#, false),
        (
            "column user-select=\"text\":\n      text \"One\" selectionchange=moved",
            false,
        ),
        (r#"input aria-label="Name" selectionchange=moved"#, false),
    ] {
        let source = format!(
            "component App:\n  state count = 0\n  action moved:\n    count = count + 1\n  view:\n    {view}\n"
        );
        let error = boot(&source).err().unwrap_or_default();
        assert_eq!(error.is_empty(), accepted, "{view}: {error}");
        assert!(
            accepted || error.contains("handlers.selectionchange-target"),
            "{error}"
        );
    }
}
