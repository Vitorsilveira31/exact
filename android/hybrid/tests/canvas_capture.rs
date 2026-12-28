//! `captureScreenshot` from the action to the host's canvas, and the answer (LLP 1020.002 D7).
#![cfg(exact_native)]

mod wire;

use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

const APP: &str = r#"component App
  state drawn = false
  state said = ""
  state covered = false
  state target = "board"
  action save
    drawn = true
    captureScreenshot("ink", "app:/tmp/whole.png")
    captureScreenshot("ink", "app:/tmp/part.png", clip=DOMRect(x=10, y=20, width=30, height=4.5))
  action saveBoard
    captureScreenshot(target, "app:/tmp/whole.png")
  action cover
    covered = true
    captureScreenshot("ink", "app:/tmp/covered.png")
    showModal("over")
  action saved(e: FrameCapture)
    said = said + `${e.path} ${e.width}x${e.height} ${e.error} ${e.message};`
  view
    column width="100%" height="100%"
      canvas id="ink" capture=saved testId="ink" inert=covered width=100 height=50
        if drawn
          view testId="line" width=80 height=2 background-color="red"
      canvas surface=board("x") id="board" testId="board" width=100 height=50
      text said testId="said"
      button "Save" press=save testId="save"
      button "Save the board" press=saveBoard testId="save-board"
      button "Cover" press=cover testId="cover"
      dialog id="over" aria-label="Saving"
        text "Saving"
"#;

fn boot() -> Result<Session, String> {
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let plan = contract::compile(APP).unwrap().encode();
    let insets = SafeAreaInsets::default();
    Session::boot(&plan, 1, viewport, insets, FixedMeasure).map_err(|error| error.to_string())
}

#[cfg(exact_canvas_capture)]
#[test]
fn a_canvas_is_saved_with_what_the_action_drew_and_answers_in_order() {
    let mut session = boot().unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let ink = mirror.by_test_id("ink").unwrap();
    let press = |session: &mut Session, mirror: &wire::Mirror, name: &str| {
        let node = mirror.by_test_id(name).unwrap();
        assert!(session.press(mirror.revision, node, mirror.nodes[&node].generation, 10));
    };
    press(&mut session, &mirror, "save");
    let scene = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let asked = mirror.revision;
    assert!(
        mirror.by_test_id("line").is_some(),
        "one scene draws and saves"
    );
    let clip = Some([10., 20., 30., 4.5]);
    assert_eq!(
        scene.captures,
        [
            (ink, "app:/tmp/whole.png".to_owned(), None, false),
            (ink, "app:/tmp/part.png".to_owned(), clip, false)
        ]
    );
    assert!(session.take_and_acknowledge_delta().is_none());

    // The check cannot know this target, so the host hears that a surface draws the canvas.
    press(&mut session, &mirror, "save-board");
    let scene = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let board = mirror.by_test_id("board").unwrap();
    let path = "app:/tmp/whole.png".to_owned();
    assert_eq!(scene.captures, [(board, path, None, true)]);

    // The command waits for the dialog, and goes before another scene can change the canvas.
    press(&mut session, &mirror, "cover");
    let covered = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(covered.captures.is_empty());
    let shown = mirror.revision;
    let command = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let path = "app:/tmp/covered.png".to_owned();
    assert_eq!(command.captures, [(ink, path, None, false)]);
    assert_eq!(mirror.revision, shown);

    let capture = exact_scene::NativeEvent::Capture as u32;
    let generation = mirror.nodes[&ink].generation;
    let mut answer = |generation, value: &str| {
        session.native_event(asked, ink, generation, capture, value.into(), 20)
    };
    assert!(answer(generation, "200\n100\n\n\napp:/tmp/whole.png"));
    assert!(answer(
        generation,
        "0\n0\nUnknownError\nThe disk is full\napp:/tmp/part.png"
    ));
    assert!(!answer(generation, "200\n100"));
    assert!(!answer(generation + 1, "1\n1\n\n\napp:/tmp/late.png"));
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let said = mirror.by_test_id("said").unwrap();
    assert_eq!(
        mirror.nodes[&said].text,
        "app:/tmp/whole.png 200x100  ;app:/tmp/part.png 0x0 UnknownError The disk is full;"
    );
}

/// A build tool that leaves the encoder out of an app gets an error, not a button that does nothing.
#[cfg(not(exact_canvas_capture))]
#[test]
fn a_library_without_the_encoder_refuses_the_app() {
    let error = boot()
        .err()
        .expect("the app needs --cfg exact_canvas_capture");
    assert!(error.contains("exact_canvas_capture"), "{error}");
}
