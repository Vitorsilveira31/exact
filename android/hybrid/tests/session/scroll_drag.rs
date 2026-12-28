//! `scrolldragstart` and `scrolldragend` on a list of the canvas, from the wire flag to the action.

use super::*;
use exact_android::FLAG_SCROLL_DRAGS;
use exact_scene::NativeEvent::{ScrollDragEnd as END, ScrollDragStart as START};

/// A refresh that arrives while a finger holds the photos, and what publishes it.
const PHOTOS: &str = r#"component App:
  state held = false
  state moving = false
  state waiting = false
  state photos = [1, 2, 3, 4, 5, 6, 7, 8]
  state landed = ""
  state locked = false
  action grab:
    held = true
    moving = true
  action release(e: ScrollDragEvent):
    held = false
    moving = e.settling
    landed = `${e.velocityY} to ${e.targetTop ?? -1}`
    if waiting && !e.settling:
      photos = [0, 1, 2, 3, 4, 5, 6, 7, 8]
      waiting = false
  action settled:
    if !held:
      moving = false
      if waiting:
        photos = [0, 1, 2, 3, 4, 5, 6, 7, 8]
        waiting = false
  action refresh:
    if moving:
      waiting = true
    else:
      photos = [0, 1, 2, 3, 4, 5, 6, 7, 8]
  action lock:
    locked = true
  view:
    main width=390 height="100%":
      text `${photos.length} photos, waiting ${waiting}, moving ${moving}, ${landed}` testId="status"
      button "Refresh" press=refresh testId="refresh"
      button "Lock" press=lock testId="lock"
      list width=390 height=300 inert=locked scrolldragstart=grab scrolldragend=release scrollend=settled testId="photos":
        for photo in photos key=photo:
          text `Photo ${photo}` height=90
      scroll width=390 height=100 scrolldragend=release testId="end-only":
        text "Hello" height=400
      scroll width=390 height=100 testId="plain":
        text "Hello" height=400
"#;

struct App {
    session: Session,
    scene: wire::Mirror,
    now: u64,
}

impl App {
    fn open() -> Self {
        let plan = contract::compile(PHOTOS).unwrap();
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

    fn send(&mut self, name: &str, kind: u32, value: &str) -> bool {
        self.send_to(self.node(name), kind, value)
    }

    fn send_to(&mut self, (id, generation): (u32, u32), kind: u32, value: &str) -> bool {
        self.now += 1;
        let ok = self.session.native_event(
            self.scene.revision,
            id,
            generation,
            kind,
            value.into(),
            self.now,
        );
        self.show();
        ok
    }

    fn press(&mut self, name: &str) {
        let (id, generation) = self.node(name);
        self.now += 1;
        assert!(self
            .session
            .press(self.scene.revision, id, generation, self.now));
        self.show();
    }

    fn status(&self) -> String {
        let id = self.scene.by_test_id("status").unwrap();
        self.scene.texts_under(id).concat()
    }
}

#[test]
fn only_a_listening_scroller_asks_the_canvas_for_its_drags() {
    let app = App::open();
    for (name, asks) in [("photos", true), ("end-only", true), ("plain", false)] {
        let flags = app.scene.nodes[&app.node(name).0].flags;
        assert_eq!(flags & FLAG_SCROLL_DRAGS != 0, asks, "{name}");
    }
}

#[test]
fn a_refresh_waits_for_the_finger_and_then_for_the_momentum() {
    let mut app = App::open();
    assert!(app.send("photos", START as u32, ""));
    app.press("refresh");
    assert_eq!(app.status(), "8 photos, waiting true, moving true, ");
    assert!(app.send("photos", END as u32, "0,0.4,0,120,1"));
    assert_eq!(
        app.status(),
        "8 photos, waiting true, moving true, 0.4 to 120"
    );
    app.send("photos", 255, "120/420");
    assert_eq!(
        app.status(),
        "9 photos, waiting false, moving false, 0.4 to 120"
    );

    let mut still = App::open();
    assert!(still.send("photos", START as u32, ""));
    still.press("refresh");
    assert!(still.send("photos", END as u32, "0,0,0,0,0"));
    assert_eq!(
        still.status(),
        "9 photos, waiting false, moving false, 0 to 0"
    );
}

#[test]
fn an_end_answers_one_start_even_on_a_scroller_that_went_inert() {
    let mut app = App::open();
    assert!(!app.send("photos", END as u32, "0,0,0,0,0"), "no start");
    assert!(app.send("photos", START as u32, ""));
    for malformed in ["", "0,0,0,0", "0,0,0,0,2", "0,NaN,0,0,0"] {
        app.send("photos", END as u32, malformed);
        assert_eq!(app.status(), "8 photos, waiting false, moving true, ");
    }
    let photos = app.node("photos");
    app.press("lock");
    assert!(app.send_to(photos, END as u32, "0,0,0,30,0"));
    let ended = "8 photos, waiting false, moving false, 0 to 30";
    assert_eq!(app.status(), ended);
    assert!(!app.send_to(photos, END as u32, "0,1,0,9,0"), "ended twice");
    assert!(!app.send_to(photos, START as u32, ""), "inert");
    assert!(!app.send_to(photos, END as u32, "0,1,0,9,0"));
    assert_eq!(app.status(), ended);

    assert!(app.send("end-only", START as u32, ""));
    assert!(app.send("end-only", END as u32, "0,-1,0,7,0"));
    assert_eq!(
        app.status(),
        "8 photos, waiting false, moving false, -1 to 7"
    );
}
