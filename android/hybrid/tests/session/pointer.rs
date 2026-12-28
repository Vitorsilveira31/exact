//! The pointer events of an element on the canvas, from the wire flag to the action.

use super::*;
use exact_scene::NativeEvent::{
    self, PointerCancel as CANCEL, PointerDown as DOWN, PointerMove as MOVE, PointerUp as UP,
};

const TALKS: &str = r#"component App:
  state log = ""
  state locked = false
  state gone = false
  state covered = false
  state hidden = false
  action down(e: PointerEvent):
    log = `${log}down ${e.pointerType} ${e.offsetX},${e.offsetY} ${e.clientX},${e.clientY} ${e.buttons} ${e.pressure} ${e.pointerId} ${e.isPrimary} ${e.shiftKey};`
  action move(e: PointerEvent):
    log = `${log}move ${e.offsetX};`
  action up(e: PointerEvent):
    log = `${log}up ${e.offsetX} ${e.buttons};`
  action cancel(e: PointerEvent):
    log = `${log}cancel ${e.offsetX} ${e.buttons};`
  action lock:
    locked = true
  action remove:
    gone = true
  action cover:
    covered = true
  action hide:
    hidden = true
  view:
    main width=390 height="100%":
      text log testId="log"
      button "Lock" press=lock testId="lock"
      button "Remove" press=remove testId="remove"
      button "Cover" press=cover testId="cover"
      button "Hide" press=hide testId="hide"
      column inert=covered display=(hidden ? "none" : "flex"):
        if !gone:
          button "Talk" pointerdown=down pointermove=move pointerup=up pointercancel=cancel disabled=locked testId="talk"
        button "Plain" pointerdown=down pointerup=up disabled=locked testId="plain"
        button "Ends" pointercancel=cancel disabled=locked testId="ends"
        button "Tap" press=lock testId="tap"
"#;

struct App {
    session: Session,
    scene: wire::Mirror,
    now: u64,
}

impl App {
    fn open() -> Self {
        let plan = contract::compile(TALKS).unwrap();
        let mut session = Session::boot(
            &plan.encode(),
            1,
            exact_engine_api::DEFAULT_VIEWPORT,
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();
        let mut scene = wire::Mirror::default();
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        Self {
            session,
            scene,
            now: 1,
        }
    }

    fn show(&mut self) {
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.scene.apply(&delta);
        }
    }

    fn node(&self, name: &str) -> (u32, u32) {
        let id = self.scene.by_test_id(name).unwrap();
        (id, self.scene.nodes[&id].generation)
    }

    fn send(&mut self, (id, generation): (u32, u32), kind: NativeEvent, value: &str) -> bool {
        self.now += 1;
        let revision = self.scene.revision;
        let (kind, now) = (kind as u32, self.now);
        let sent = self
            .session
            .native_event(revision, id, generation, kind, value.into(), now);
        self.show();
        sent
    }

    fn press(&mut self, name: &str) {
        let (id, generation) = self.node(name);
        self.now += 1;
        assert!(self
            .session
            .press(self.scene.revision, id, generation, self.now));
        self.show();
    }

    /// What the actions heard since the last call.
    fn heard(&self, before: &str) -> String {
        let id = self.scene.by_test_id("log").unwrap();
        let log = self.scene.texts_under(id).concat();
        log.strip_prefix(before).unwrap().to_owned()
    }
}

const HELD: &str = "3,4,23,24,0.25,1,17";
const LIFTED: &str = "5,4,25,24,0,0,16";

#[test]
fn a_hold_reports_the_finger_and_ends_with_a_release_or_a_cancel() {
    let mut app = App::open();
    let hears = |name| app.scene.nodes[&app.node(name).0].pointer;
    assert_eq!(
        ["talk", "plain", "ends", "tap"].map(hears),
        [Some(true), Some(false), Some(false), None]
    );
    let talk = app.node("talk");
    assert!(app.send(talk, DOWN, HELD));
    assert!(app.send(talk, MOVE, "4,4,24,24,0.5,1,16"));
    assert!(app.send(talk, UP, LIFTED));
    let held = "down touch 3,4 23,24 1 0.25 1 true true;";
    let first = format!("{held}move 4;up 5 0;");
    assert_eq!(app.heard(""), first);
    assert!(app.send(talk, DOWN, HELD));
    assert!(app.send(talk, CANCEL, LIFTED));
    let second = format!("{first}{held}cancel 5 0;");
    assert_eq!(app.heard(&first), format!("{held}cancel 5 0;"));
    // Without a `pointercancel` action the press ends with `pointerup`.
    let plain = app.node("plain");
    assert!(!app.send(plain, MOVE, "4,4,24,24,0.5,1,16"));
    assert!(app.send(plain, CANCEL, LIFTED));
    assert_eq!(app.heard(&second), "up 5 0;");
    let ends = app.node("ends");
    assert!(!app.send(ends, UP, LIFTED));
    assert!(app.send(ends, CANCEL, "6,4,26,24,0,0,16"));
    assert_eq!(app.heard(&second), "up 5 0;cancel 6 0;");
}

#[test]
fn a_hold_ends_once_on_an_element_that_the_app_disabled_covered_or_hid() {
    for (change, kind) in [
        ("lock", UP),
        ("lock", CANCEL),
        ("cover", CANCEL),
        ("cover", UP),
        ("hide", CANCEL),
    ] {
        let mut app = App::open();
        let (talk, plain, tap) = (app.node("talk"), app.node("plain"), app.node("tap"));
        app.press(change);
        assert!(app.send(talk, kind, LIFTED), "{change} {kind:?}");
        assert_eq!(app.heard(""), "cancel 5 0;", "{change} {kind:?}");
        assert!(app.send(plain, kind, LIFTED), "{change} {kind:?}");
        assert_eq!(app.heard("cancel 5 0;"), "up 5 0;", "{change} {kind:?}");
        // It starts no other press, and an element without an action hears nothing. The canvas
        // finds no hidden element under a finger.
        if change != "hide" {
            app.send(talk, DOWN, HELD);
        }
        app.send(tap, kind, LIFTED);
        assert_eq!(app.heard("cancel 5 0;up 5 0;"), "", "{change} {kind:?}");
    }
}

#[test]
fn an_element_that_left_hears_nothing_and_a_broken_record_is_refused() {
    let mut app = App::open();
    let talk = app.node("talk");
    for (kind, record) in [
        (DOWN, ""),
        (DOWN, "3,4,23,24,0.5,0,16"),
        (DOWN, "3,4,23,24,0.5,1,48"),
        (UP, "3,4,23,24,0.5,1,16"),
        (CANCEL, "3,4,23,24,0.5,1,16"),
        (MOVE, "3,4,23,24,2,1,16"),
    ] {
        assert!(!app.send(talk, kind, record), "{kind:?} {record}");
    }
    app.press("remove");
    assert!(!app.send(talk, CANCEL, LIFTED));
    assert_eq!(app.heard(""), "");
}
