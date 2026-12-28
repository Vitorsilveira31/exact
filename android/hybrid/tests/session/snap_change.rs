//! `scrollsnapchange` on a shelf of the canvas, from the node the canvas names to the record.

use super::*;
use exact_scene::NativeEvent::ScrollSnapChange as SNAP;

const SHELVES: &str = r#"component App:
  state books = ["A", "B", "C"]
  state heard = ""
  state scrolls = 0
  state locked = false
  action settled(e: SnapEvent):
    heard = `${e.snapTargetInline?.id ?? "none"}:${e.snapTargetInline?.key ?? "none"} ${e.snapTargetBlock?.id ?? "none"}`
  action moved(x: number, y: number):
    scrolls = scrolls + 1
  action insert:
    books = ["A", "N", "B", "C"]
  action drop:
    books = ["A", "C"]
  action lock:
    locked = true
  view:
    main width=390 height="100%":
      text `${heard}|${scrolls}` testId="status"
      button "Insert" press=insert testId="insert"
      button "Drop" press=drop testId="drop"
      button "Lock" press=lock testId="lock"
      scroll testId="shelf" inert=locked width=240 height=100 overflow-x="scroll" overflow-y="hidden" scroll-snap-type="x mandatory" scroll=moved scrollsnapchange=settled:
        row gap=12:
          for name in books key=`book-${name}`:
            Card(name=name)
          for year in [1998, 2001] key=year:
            column testId=`${year}` width=144 flex-shrink=0 scroll-snap-align="center":
              text `${year}`
          column testId="last" id="last" width=144 flex-shrink=0 scroll-snap-align="center":
            text "Last"
      scroll testId="plain" width=240 height=100 overflow-x="scroll" overflow-y="hidden":
        text "Hello" width=900

component Card(name: string):
  view:
    column testId=name id=name width=144 flex-shrink=0 scroll-snap-align="center":
      text name
"#;

struct App {
    session: Session,
    scene: wire::Mirror,
    now: u64,
}

impl App {
    fn open() -> Self {
        let plan = contract::compile(SHELVES).unwrap();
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

    fn send(&mut self, (id, generation): (u32, u32), value: &str) -> bool {
        self.now += 1;
        let revision = self.scene.revision;
        let (kind, now) = (SNAP as u32, self.now);
        let sent = self
            .session
            .native_event(revision, id, generation, kind, value.into(), now);
        self.show();
        sent
    }

    /// What the action hears when the shelf comes to rest on this element.
    fn rest_on(&mut self, name: &str) -> String {
        let (id, generation) = self.node(name);
        assert!(self.send(self.node("shelf"), &format!("0,0,{id},{generation}")));
        self.heard()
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

    fn heard(&self) -> String {
        self.status().split('|').next().unwrap().to_owned()
    }
}

#[test]
fn a_shelf_reports_the_id_and_the_loop_key_of_its_element() {
    let mut app = App::open();
    assert_eq!(app.rest_on("B"), "B:book-B none");
    assert_eq!(app.rest_on("2001"), ":2001 none");
    assert_eq!(app.rest_on("last"), "last:none none");
    let shelf = app.node("shelf");
    assert!(app.send(shelf, "0,0,0,0"));
    assert_eq!(app.heard(), "none:none none");
    app.press("insert");
    assert_eq!(app.rest_on("B"), "B:book-B none");
    let (id, generation) = app.node("C");
    assert!(app.send(shelf, &format!("{id},{generation},0,0")));
    assert_eq!(app.heard(), "none:none C");
}

#[test]
fn an_element_that_left_before_the_event_is_none() {
    let mut app = App::open();
    let (id, generation) = app.node("B");
    app.press("drop");
    let shelf = app.node("shelf");
    assert!(app.send(shelf, &format!("0,0,{id},{generation}")));
    assert_eq!(app.heard(), "none:none none");
}

#[test]
fn the_event_follows_a_scroll_that_redrew_and_reaches_an_inert_shelf() {
    let mut app = App::open();
    let shelf = app.node("shelf");
    let (id, generation) = app.node("B");
    let revision = app.scene.revision;
    assert!(app.session.scroll(shelf.0, 108.0, 2));
    // The canvas has not shown the scroll's own change yet.
    assert!(app.session.native_event(
        revision,
        shelf.0,
        shelf.1,
        SNAP as u32,
        format!("0,0,{id},{generation}"),
        3
    ));
    app.show();
    assert_eq!(app.status(), "B:book-B none|1");
    let (id, generation) = app.node("C");
    app.press("lock");
    assert!(app.send(shelf, &format!("0,0,{id},{generation}")));
    assert_eq!(app.heard(), "C:book-C none");
}

#[test]
fn only_the_listening_shelf_takes_a_whole_event() {
    let mut app = App::open();
    let (shelf, plain) = (app.node("shelf"), app.node("plain"));
    for malformed in ["", "0,0,0", "0,0,0,0,0", "0,0,x,1", "0,0,-1,1"] {
        app.send(shelf, malformed);
        assert_eq!(app.status(), "|0", "{malformed}");
    }
    assert!(!app.send(plain, "0,0,0,0"));
    // On a scroller this bit asks the canvas to say when it rests.
    let asks = |(id, _)| app.scene.nodes[&id].autofocus;
    assert_eq!([asks(shelf), asks(plain)], [true, false]);
    assert!(app.scene.nodes[&shelf.0].reports_scroll_x);
}
