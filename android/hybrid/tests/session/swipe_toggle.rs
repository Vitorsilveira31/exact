//! `toggle` on a row with `delete=`, from the wire bit to the action (LLP 1263.004 D14).

use super::*;
use exact_android::FLAG_SWIPE_ROW;

/// A row in each of the three places that take `delete=`.
pub(super) fn app(list: &str, toggle: &str) -> String {
    format!(
        r#"component App:
  state items = ["a", "b", "c"]
  state log = ""
  action remove(item: string):
    items = items.filter(i => i != item)
  action changed(item: string, e: ToggleEvent):
    log = `${{log}} ${{item}}:${{e.oldState}}>${{e.newState}}`
  view:
    column width=390 height="100%":
      text `log${{log}}` testId="log"
      {list}
            for i in items key=i:
              row width="100%" height=48 delete=remove(i) {toggle} testId=`row-${{i}}`:
                text i
"#
    )
}

pub(super) const GROUPED: &str = "list listStyle=\"inset-grouped\" flex=1:\n          section:";
pub(super) const PLAIN: &str = "list flex=1:\n          if true:";
pub(super) const CARDS: &str = "scroll flex=1:\n          column:";
const TOGGLE: &str = "toggle=changed(i)";

pub(super) struct App {
    session: Session,
    pub(super) scene: wire::Mirror,
    now: u64,
}

impl App {
    pub(super) fn new(source: &str) -> Self {
        Self::boot(source, false)
    }

    pub(super) fn boot(source: &str, dark: bool) -> Self {
        let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e:?}\n{source}"));
        let viewport = exact_engine_api::DEFAULT_VIEWPORT;
        let insets = SafeAreaInsets::default();
        let inputs = exact_android::BootInputs {
            dark,
            ..Default::default()
        };
        let plan = plan.encode();
        let session =
            Session::boot_with_inputs(&plan, 1, viewport, insets, FixedMeasure, inputs).unwrap();
        let mut app = Self {
            session,
            scene: wire::Mirror::default(),
            now: 0,
        };
        app.show();
        app
    }

    fn show(&mut self) {
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.scene.apply(&delta);
        }
    }

    pub(super) fn set_error(&mut self, light: u32, dark: u32) {
        let words: [i32; 24] = std::array::from_fn(|i| match i {
            11 => light as i32,
            23 => dark as i32,
            _ => -1,
        });
        assert!(self.session.set_dynamic_palette(&words).unwrap());
        self.show();
    }

    pub(super) fn press(&mut self, id: u32, generation: u32) -> bool {
        self.now += 1;
        let revision = self.scene.revision;
        let taken = self.session.press(revision, id, generation, self.now);
        self.show();
        taken
    }

    fn log(&self) -> String {
        let id = self.scene.by_test_id("log").unwrap();
        self.scene.texts_under(id).concat()
    }

    /// The scroll of a row's swipe, with the offsets that show its content and its button.
    pub(super) fn swipe(&self, item: &str) -> (u32, f32, f32) {
        let id = |suffix| self.scene.by_test_id(&format!("row-{item}{suffix}"));
        let content = &self.scene.nodes[&id("").unwrap()];
        let scroll = &self.scene.nodes[&content.parent];
        assert_eq!(
            self.scene.nodes[&id("-delete").unwrap()].parent,
            content.parent
        );
        let end = scroll.content_width - scroll.frame[2];
        (content.parent, content.frame[0], end)
    }

    fn rest(&mut self, item: &str, open: bool) {
        let (id, closed, opened) = self.swipe(item);
        self.rest_at(id, if open { opened } else { closed });
    }

    fn rest_at(&mut self, id: u32, offset: f32) {
        assert!(self.report(id, offset));
    }

    /// Whether the engine took the turn of a scroll that came to rest.
    fn report(&mut self, id: u32, offset: f32) -> bool {
        self.now += 1;
        let (revision, generation) = (self.scene.revision, self.scene.nodes[&id].generation);
        // As the canvas prints its floats.
        let range = format!("{offset:?}/100.0");
        let taken = self
            .session
            .native_event(revision, id, generation, 255, range, self.now);
        self.show();
        taken
    }
}

#[test]
fn a_row_says_once_that_its_delete_opened_and_once_that_it_closed() {
    for list in [GROUPED, PLAIN, CARDS] {
        let mut app = App::new(&app(list, TOGGLE));
        let scroll = &app.scene.nodes[&app.swipe("a").0];
        assert!(scroll.autofocus && scroll.reports_scroll_x, "{list}");

        app.rest("a", false);
        assert_eq!(app.log(), "log", "a drag that went back opened nothing");
        app.rest("a", true);
        app.rest("a", true);
        assert_eq!(app.log(), "log a:closed>open", "{list}");
        app.rest("b", true);
        app.rest("a", false);
        app.rest("a", false);
        let both = "log a:closed>open b:closed>open a:open>closed";
        assert_eq!(app.log(), both, "{list}");
        app.rest("a", true);
        assert_eq!(app.log(), format!("{both} a:closed>open"));
        // A row that nobody has dragged starts at 0, also where its content has an inset.
        app.rest_at(app.swipe("a").0, 0.);
        assert_eq!(app.log(), format!("{both} a:closed>open a:open>closed"));
    }
}

/// A right-to-left row has its Delete at the left edge, where offsets start.
#[test]
fn a_right_to_left_row_opens_at_its_left_edge() {
    for list in [PLAIN, CARDS] {
        let source = app(list, TOGGLE).replace(
            "column width=390 height=\"100%\":",
            "column width=390 height=\"100%\" direction=\"rtl\":",
        );
        let mut app = App::new(&source);
        let (row, content, closed) = app.swipe("a");
        let delete = app.scene.by_test_id("row-a-delete").unwrap();
        assert!(app.scene.nodes[&delete].frame[0] < content, "{list}");
        for (offset, log) in [
            (closed, "log"),
            (0., "log a:closed>open"),
            // Where a synchronous `ListActionEvent` leaves the row.
            (closed - 0.25, "log a:closed>open a:open>closed"),
        ] {
            app.rest_at(row, offset);
            assert_eq!(app.log(), log, "{list}");
        }
    }
}

/// A refused action changed nothing, so the row's next rest at that end asks again.
#[test]
fn a_refused_action_runs_again_at_the_next_rest() {
    let source = app(PLAIN, TOGGLE)
        .replace("state log = \"\"", "state log = \"\"\n  state parts = 1.5\n  action mend:\n    parts = parts == 1 ? 1.5 : 1")
        .replace("= `${log}", "= `${range(parts).length > 0 ? log : `none`}")
        .replace(
            "      text `log",
            "      button \"Mend\" press=mend testId=\"mend\"\n      text `log",
        );
    let mut app = App::new(&source);
    let mend = |app: &mut App| {
        app.now += 1;
        let button = app.scene.by_test_id("mend").unwrap();
        let generation = app.scene.nodes[&button].generation;
        assert!(app
            .session
            .press(app.scene.revision, button, generation, app.now));
        app.show();
    };
    let (row, closed, opened) = app.swipe("a");
    assert!(!app.report(row, opened) && app.log() == "log");
    mend(&mut app);
    app.rest("a", true);
    assert_eq!(app.log(), "log a:closed>open");
    mend(&mut app);
    assert!(!app.report(row, closed) && app.log() == "log a:closed>open");
    mend(&mut app);
    app.rest("a", false);
    assert_eq!(app.log(), "log a:closed>open a:open>closed");
}

#[test]
fn an_open_row_that_leaves_says_that_it_closed() {
    let mut app = App::new(&app(GROUPED, TOGGLE));
    app.rest("b", true);
    let delete = app.scene.by_test_id("row-b-delete").unwrap();
    let generation = app.scene.nodes[&delete].generation;
    assert!(app.session.press(app.scene.revision, delete, generation, 9));
    app.show();
    assert!(app.scene.by_test_id("row-b").is_none());
    assert_eq!(app.log(), "log b:closed>open b:open>closed");

    // A row that leaves with its actions hidden says nothing.
    let delete = app.scene.by_test_id("row-a-delete").unwrap();
    let generation = app.scene.nodes[&delete].generation;
    assert!(app
        .session
        .press(app.scene.revision, delete, generation, 10));
    app.show();
    assert_eq!(app.log(), "log b:closed>open b:open>closed");
}

#[test]
fn a_row_with_state_of_its_own_can_leave_while_it_is_open() {
    let source = r#"component App:
  state items = ["a", "b"]
  action remove(item: string):
    items = items.filter(i => i != item)
  view:
    column width=390 height="100%":
      text "log" testId="log"
      scroll flex=1:
        column:
          for i in items key=i:
            Message(name=i, gone=remove(i))

component Message(name: string, gone: action):
  state shown = false
  state times = 0
  action changed(e: ToggleEvent):
    times = times + 1
    shown = e.newState == "open"
  view:
    row width="100%" height=48 delete=gone toggle=changed testId=`row-${name}`:
      text (shown ? "open" : "closed") testId=`state-${name}`
"#;
    let mut app = App::new(source);
    let state = |app: &App, name: &str| {
        let id = app.scene.by_test_id(&format!("state-{name}")).unwrap();
        app.scene.texts_under(id).concat()
    };
    app.rest("a", true);
    assert_eq!([state(&app, "a"), state(&app, "b")], ["open", "closed"]);
    app.rest("a", false);
    assert_eq!(state(&app, "a"), "closed");
    app.rest("a", true);
    let delete = app.scene.by_test_id("row-a-delete").unwrap();
    let generation = app.scene.nodes[&delete].generation;
    assert!(app.session.press(app.scene.revision, delete, generation, 9));
    app.show();
    assert!(app.scene.by_test_id("row-a").is_none());
    app.rest("b", true);
    assert_eq!(state(&app, "b"), "open");
}

#[test]
fn a_row_without_toggle_asks_for_no_report() {
    let app = App::new(&app(GROUPED, ""));
    let scroll = &app.scene.nodes[&app.swipe("a").0];
    assert!(!scroll.autofocus && !scroll.reports_scroll_x);
}

/// The canvas closes the open one of the marked rows, whether or not the app hears it. It takes the
/// first child of a marked row for the content, which only the row of a `delete=` promises.
#[test]
fn each_delete_row_and_no_other_scroller_is_marked_for_the_canvas() {
    for list in [GROUPED, PLAIN, CARDS] {
        for toggle in [TOGGLE, ""] {
            let strip = r#"scroll height=40 scroll-snap-type="x mandatory" overflow-x="auto":
        text "Strip"
      scroll height=40 swipeContent="own" swipeLeading="pin" scroll-snap-type="x mandatory" overflow-x="auto":
        button "Pin" id="pin" press=remove("a") scroll-snap-align="start"
        text "Own" id="own" width="100%" flex-shrink=0 scroll-snap-align="start"
      text `log"#;
            let app = App::new(&app(list, toggle).replace("text `log", strip));
            let mut marked = Vec::new();
            for (&id, node) in &app.scene.nodes {
                if node.flags & flag::SCROLLS != 0 && node.flags & FLAG_SWIPE_ROW != 0 {
                    marked.push(id);
                }
            }
            marked.sort_unstable();
            let mut rows = ["a", "b", "c"].map(|item| app.swipe(item).0);
            rows.sort_unstable();
            assert_eq!(marked, rows, "{list} {toggle}");
        }
    }
}
