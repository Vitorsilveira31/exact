//! A `details` on Android's wire: its row, its arrow, its state and what is closed.
#![cfg(exact_native)]

mod wire;

use exact_android::{FixedMeasure, Session, FLAG_AX_COLLAPSED, FLAG_AX_EXPANDED};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};
use wire::{Mirror, COVERED, PRESSABLE};

/// `NATIVE_EVENT_CHANGE` in `ExactActivity.kt`.
const CHANGE: u32 = 20;

const NOTES: &str = r##"component App:
  state expanded = false
  state draft = ""
  state heard = ""
  state saved = ""
  action changed(e: ToggleEvent):
    heard = heard + `${e.oldState}>${e.newState} `
    expanded = e.newState == "open"
  action flip:
    expanded = !expanded
  action typed(text: string):
    draft = text
  action save(text: string):
    saved = text
  view:
    column width=300 height=600:
      button "Flip" press=flip testId="flip"
      text heard testId="heard"
      text saved testId="saved"
      list height=400 testId="list":
        text "Before" height=300
        details open=expanded toggle=changed STYLE testId="note":
          summary testId="label":
            text "Add note" color="#ff0000"
          textarea value=draft input=typed change=save aria-label="Note" testId="field"
          button "Clear" press=flip text-align="start" testId="clear"
        text "After" height=600 testId="after"
"##;

struct App(Session, Mirror, u64);

impl App {
    fn boot(style: &str) -> App {
        App::start(&NOTES.replace("STYLE", style))
    }

    fn start(source: &str) -> App {
        let path = std::path::Path::new("app.contract");
        let mut compiler = contract::CompileSession::new();
        let report = compiler.check_path_source_for_target(path, source, Some("android"));
        assert!(
            report.ok,
            "{:?}",
            report.diagnostics.first().map(|d| &d.error)
        );
        let dir = tempfile::tempdir().unwrap();
        let file = dir.path().join("app.contract");
        std::fs::write(&file, source).unwrap();
        let compiled = contract::compile_path_ported_for_target(&file, "android");
        let Ok(contract::PortCompiled::Ordinary(plan, _)) = compiled else {
            panic!("expected an ordinary plan")
        };
        assert!(exact_core_plan::disclosures(&plan));
        let insets = SafeAreaInsets::default();
        let plan = plan.encode();
        let session = Session::boot(&plan, 1, DEFAULT_VIEWPORT, insets, FixedMeasure).unwrap();
        let mut app = App(session, Mirror::default(), 0);
        app.commit();
        app
    }

    fn commit(&mut self) {
        let delta = self.0.take_and_acknowledge_delta().unwrap();
        self.1.apply(&delta);
    }

    fn id(&self, name: &str) -> u32 {
        self.1.any_by_test_id(name)[0]
    }

    fn node(&self, name: &str) -> &wire::Node {
        &self.1.nodes[&self.id(name)]
    }

    fn press(&mut self, name: &str) -> bool {
        self.2 += 1;
        let (id, generation) = (self.id(name), self.node(name).generation);
        let pressed = self.0.press(self.1.revision, id, generation, self.2);
        self.commit();
        pressed
    }

    fn arrow(&self) -> u32 {
        *self.node("label").children.last().unwrap()
    }

    /// Whether the field or a box around it is hidden.
    fn closed(&self) -> bool {
        let up = |id: &u32| Some(self.1.nodes[id].parent).filter(|p| *p != 0);
        std::iter::successors(Some(self.id("field")), up)
            .any(|id| self.1.nodes[&id].flags & COVERED != 0)
    }
}

#[test]
fn a_press_opens_the_section_once_and_its_summary_stays_in_place() {
    let mut app = App::boot("");
    let label = app.id("label");
    let place = app.1.absolute(label);
    let list = app.node("list").clone();
    let state = |app: &App| app.node("label").flags & (FLAG_AX_COLLAPSED | FLAG_AX_EXPANDED);
    assert_eq!(state(&app), FLAG_AX_COLLAPSED);
    assert_ne!(app.node("label").flags & PRESSABLE, 0);
    assert!(app.closed());
    let shut = app.1.nodes[&app.arrow()].image_url.clone();

    assert!(app.press("label"));
    assert_eq!(app.node("heard").text, "closed>open ");
    assert_eq!(state(&app), FLAG_AX_EXPANDED);
    assert!(!app.closed());
    assert_eq!(app.1.absolute(label), place);
    assert_eq!(app.node("list").requested_scroll, list.requested_scroll);
    assert!(app.node("list").content_height > list.content_height);
    let open = app.1.nodes[&app.arrow()].image_url.clone();
    assert!(shut.starts_with("exact-vec:") && open.starts_with("exact-vec:"));
    assert_ne!(shut, open);

    // Another action closes it without an event.
    assert!(app.press("flip"));
    assert_eq!(app.node("heard").text, "closed>open ");
    assert!(app.closed());
    assert_eq!(app.1.absolute(label), place);
}

#[test]
fn the_arrow_stands_at_the_far_edge_in_the_colour_of_a_row_that_a_finger_can_hit() {
    // Without the inset of a list's row.
    let page = NOTES.replace("list height=400", "column height=400");
    for (style, rtl) in [
        ("color=\"#0000ff\"", false),
        ("color=\"#0000ff\" direction=\"rtl\"", true),
    ] {
        let app = App::start(&page.replace("STYLE", style));
        let [x, _, width, height] = app.1.absolute(app.id("label"));
        assert_eq!((width, height), (300.0, 48.0));
        let arrow = app.1.absolute(app.arrow());
        assert_eq!(arrow[2..], [24.0, 24.0]);
        let edge = if rtl { x } else { x + width - 24.0 };
        assert_eq!(arrow[0], edge, "{style}");
        // The colour of the row, and not that of the text in the label.
        assert_eq!(app.1.nodes[&app.arrow()].text_color, 0xFF00_00FF);
    }
}

#[test]
fn a_finger_can_hit_any_summary_whose_app_sets_no_smaller_height() {
    let page = NOTES.replace("STYLE", "") + "\nstyle Low\n  min-height = 30\n";
    for (own, height) in [
        ("display=\"flex\"", 48.0),
        ("display=\"flex\" padding=4", 48.0),
        ("display=\"flex\" min-height=30", 30.0),
        ("min-height=30", 30.0),
        ("class=Low", 30.0),
    ] {
        let label = format!("summary testId=\"label\" {own}:");
        let app = App::start(&page.replace("summary testId=\"label\":", &label));
        assert_eq!(app.1.absolute(app.id("label"))[3], height, "{own}");
    }
}

#[test]
fn an_edit_that_ends_as_its_section_closes_reaches_the_app() {
    let mut app = App::boot("");
    app.press("label");
    let (field, generation) = (app.id("field"), app.node("field").generation);
    assert!(app
        .0
        .text(app.1.revision, field, generation, "Milk".into(), 9));
    app.commit();
    app.press("label");
    assert!(app.closed());
    assert!(app
        .0
        .native_event(app.1.revision, field, generation, CHANGE, "Milk".into(), 10));
    app.commit();
    assert_eq!(app.node("saved").text, "Milk");
    app.press("label");
    assert_eq!(
        (app.id("field"), app.node("field").text.as_str()),
        (field, "Milk")
    );
}
