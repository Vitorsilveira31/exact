//! A long press or a right click: its action, and the menu that opens at the finger.

use super::dialog_tests::{boot_popovers, pump_all};
use super::wire::Mirror;
use exact_android::Session;

const CONTEXTMENU: u32 = 18;
/// What stands in for a box when the menu opens at a point.
const POINT: u32 = u32::MAX - 1;

const APP: &str = r#"component App:
  state log = ""
  state named = true
  state rows = ["one"]
  action note(what: string):
    log = `${log}${what} `
  action aim(what: string, e: PointerEvent):
    log = `${log}${what} ${e.offsetX},${e.offsetY} ${e.clientX},${e.clientY} ${e.button} ${e.buttons} ${e.pointerType} `
  action own:
    preventDefault()
    log = `${log}own `
  action unname:
    named = false
  action swap:
    rows = ["two"]
  view:
    main:
      row contextmenu=aim("row") contextPopover="menu" testId="row":
        text "Name" testId="name"
        button "Press" press=note("press") testId="press"
        column contextmenu=note("inner") testId="inner":
          text "Inner" testId="inner-text"
        button "Locked" press=note("no") contextmenu=note("no") disabled=true testId="locked"
        column contextmenu=own testId="own"
        button "Deep" contextPopover="history" testId="deep"
      button "Back" press=note("back") contextPopover="history" testId="back"
      column contextmenu=unname contextPopover=(named ? "menu" : "") testId="unnamed"
      for entry in rows key=entry:
        column contextmenu=swap contextPopover="menu" testId=entry
      column testId="plain"
      button "More" popovertarget="menu" testId="more"
      column id="menu" popover="auto" role="menu" aria-label="Row":
        button "Delete" press=note("delete") popovertarget="menu" popovertargetaction="hide" testId="delete"
      column id="history" popover="auto" role="menu" aria-label="History":
        button "First" popovertarget="history" popovertargetaction="hide" testId="first"
      text log testId="log"
"#;

struct App {
    session: Session,
    scene: Mirror,
    now: u64,
}

impl App {
    fn new() -> Self {
        let (session, scene) = boot_popovers(APP);
        Self {
            session,
            scene,
            now: 0,
        }
    }

    fn target(&mut self, name: &str) -> (u32, u32) {
        self.now += 1;
        let node = self.scene.any_by_test_id(name)[0];
        (node, self.scene.nodes[&node].generation)
    }

    fn press(&mut self, name: &str) {
        let (node, generation) = self.target(name);
        let revision = self.scene.revision;
        assert!(self.session.press(revision, node, generation, self.now));
        pump_all(&mut self.session, &mut self.scene);
    }

    fn hold(&mut self, name: &str, value: &str) -> bool {
        let (node, generation) = self.target(name);
        let revision = self.scene.revision;
        let heard = self.session.native_event(
            revision,
            node,
            generation,
            CONTEXTMENU,
            value.into(),
            self.now,
        );
        pump_all(&mut self.session, &mut self.scene);
        heard
    }

    /// The open menus by name, each with its place, and what the actions wrote since the last call.
    fn seen(&mut self) -> (Vec<(String, Option<[u32; 3]>)>, String) {
        let tail = self.scene.dialogs.as_ref().unwrap();
        let row = |id: &u32| tail.dialogs.iter().find(|row| row.node == *id).unwrap();
        let menus = tail.open_stack.iter().map(row);
        let menus = menus.map(|row| (row.title.clone(), row.place)).collect();
        let node = self.scene.by_test_id("log").unwrap();
        (menus, self.scene.texts_under(node).concat())
    }
}

fn at(name: &str, x: f32, y: f32) -> Vec<(String, Option<[u32; 3]>)> {
    vec![(name.into(), Some([POINT, x.to_bits(), y.to_bits()]))]
}

#[test]
fn the_canvas_learns_which_elements_wait_for_a_long_press() {
    let app = App::new();
    let node = |name: &str| app.scene.any_by_test_id(name)[0];
    let parent = |name: &str| app.scene.nodes[&node(name)].parent;
    let (menu, history) = (parent("delete"), parent("first"));
    for (name, context) in [
        ("row", Some((true, menu))),
        ("inner", Some((true, 0))),
        ("back", Some((false, history))),
        ("press", None),
        ("plain", None),
        ("more", None),
    ] {
        assert_eq!(app.scene.nodes[&node(name)].context, context, "{name}");
    }
}

#[test]
fn a_long_press_runs_the_closest_action_and_opens_the_closest_menu() {
    const FINGER: &str = "3,4,30,40.5,0,0,16";
    let note = "row 3,4 30,40.5 -1 0 touch ";
    for (name, log) in [
        ("row", note),
        ("name", note),
        // Its own press does not run.
        ("press", note),
        // A disabled element passes the press on.
        ("locked", note),
        ("inner-text", "inner "),
    ] {
        let mut app = App::new();
        assert!(app.hold(name, FINGER), "{name}");
        assert_eq!(app.seen(), (at("Row", 30., 40.5), log.into()), "{name}");
        app.press("delete");
        assert_eq!(app.seen(), (vec![], format!("{log}delete ")), "{name}");
        // The next opening from a button does not keep the point.
        app.press("more");
        assert_eq!(app.seen().0, [("Row".into(), None)], "{name}");
    }

    let mut app = App::new();
    assert!(app.hold("deep", FINGER));
    let seen = (at("History", 30., 40.5), note.into());
    assert_eq!(app.seen(), seen, "the action and the menu of two elements");

    let mut app = App::new();
    app.press("more");
    assert!(app.hold("row", FINGER));
    let seen = (at("Row", 30., 40.5), note.into());
    assert_eq!(app.seen(), seen, "an open menu moves to the finger");

    let mut app = App::new();
    assert!(app.hold("back", FINGER));
    assert_eq!(app.seen(), (at("History", 30., 40.5), String::new()));
    app.press("first");
    app.press("back");
    assert_eq!(app.seen(), (vec![], "back ".into()));
    assert!(
        app.hold("row", "3,4,8,9,0,2,2"),
        "a right click with Control"
    );
    let log = "back row 3,4 8,9 2 2 mouse ";
    assert_eq!(app.seen(), (at("Row", 8., 9.), log.into()));
}

#[test]
fn a_long_press_can_leave_the_menu_closed() {
    const FINGER: &str = "1,2,3,4,0,0,16";
    let mut app = App::new();
    assert!(app.hold("own", FINGER));
    assert_eq!(app.seen(), (vec![], "own ".into()), "preventDefault()");
    assert!(app.hold("row", FINGER), "the next press is another event");
    assert_eq!(app.seen().0, at("Row", 3., 4.));
    app.press("delete");

    assert!(app.hold("unnamed", FINGER));
    assert_eq!(app.seen().0, [], "its action took the menu away");
    assert!(app.hold("one", FINGER));
    assert_eq!(app.seen().0, [], "its action took the row away");
    app.target("two");
    assert!(!app.hold("plain", FINGER), "nothing around it asks");
    let log = app.seen().1;
    for value in ["", "1,2,3", "1,2,x,4,0,0,16", "1,2,3,4,0,1,16"] {
        assert!(!app.hold("row", value), "{value}");
        assert_eq!(app.seen(), (vec![], log.clone()), "{value}");
    }
}
