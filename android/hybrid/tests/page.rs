//! Android session publication of `exactPage()` visibility and focus.

mod wire;

use exact_android::{FixedMeasure, Session};
use exact_engine_api::Viewport;
use wire::Mirror;

const PAGE_APP: &str = r#"
type Page = { visibilityState: string, persisted: bool, hasFocus: bool }
component App:
  resource page = exactPage() as shape Page
  view:
    text(`${page.visibilityState} ${page.persisted ? "kept" : "live"} ${page.hasFocus ? "key" : "idle"}`, testId="state")
"#;

fn viewport() -> Viewport {
    Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    }
}

fn boot(source: &str) -> (Session, Mirror) {
    let plan = contract::compile(source).expect("compile").encode();
    let session = Session::boot(&plan, 1, viewport(), Default::default(), FixedMeasure).unwrap();
    (session, Mirror::default())
}

fn state(session: &mut Session, mirror: &mut Mirror) -> String {
    if let Some(delta) = session.take_and_acknowledge_delta() {
        mirror.apply(&delta);
    }
    let id = mirror.by_test_id("state").expect("state node");
    mirror.nodes[&id].text.clone()
}

#[test]
fn the_activity_lifecycle_reaches_visibility_state_and_focus() {
    let (mut session, mut mirror) = boot(PAGE_APP);
    // The first frame precedes the first window focus callback.
    assert_eq!(state(&mut session, &mut mirror), "visible live idle");
    for (focused, hidden, expected) in [
        (true, false, "visible live key"),
        (false, false, "visible live idle"),
        (false, true, "hidden live idle"),
        (false, false, "visible live idle"),
        (true, false, "visible live key"),
    ] {
        assert!(session.set_window_visibility(focused, hidden, 0));
        assert_eq!(state(&mut session, &mut mirror), expected);
        assert!(!session.set_window_visibility(focused, hidden, 0));
        assert!(session.take_and_acknowledge_delta().is_none());
    }
}

#[test]
fn an_app_that_reads_no_page_ignores_the_lifecycle() {
    let (mut session, mut mirror) = boot(
        r#"component App:
  view:
    text("Hello", testId="state")
"#,
    );
    assert_eq!(state(&mut session, &mut mirror), "Hello");
    assert!(!session.set_window_visibility(false, true, 0));
    assert!(session.take_and_acknowledge_delta().is_none());
}

#[test]
fn a_visibility_task_runs_once_for_each_change_of_its_own_window() {
    let source = include_str!("fixtures/multi-window/app.contract")
        .replace(
            "component App",
            r#"type Page = { visibilityState: string }
component App
  resource page = exactPage() as shape Page
  state count = 0
  action counted
    count = count + 1
  task seen key=page.visibilityState
    change(counted)"#,
        )
        .replace(
            "      outlet",
            "      text `${count}` testId=\"state\"\n      outlet",
        );
    let plan = contract::compile(&source).unwrap().encode();
    let app = exact_android::window::AndroidApp::from_bytes(&plan).unwrap();
    let open = |id| {
        let mut session = Session::new_in_app(
            &app,
            id,
            id == 1,
            false,
            "/",
            None,
            viewport(),
            Default::default(),
            FixedMeasure,
            || {},
        )
        .unwrap();
        let mut mirror = Mirror::default();
        assert_eq!(state(&mut session, &mut mirror), "0");
        run_task(&mut session);
        assert_eq!(state(&mut session, &mut mirror), "1");
        (session, mirror)
    };
    let (mut first, mut shown) = open(1);
    let (mut second, _) = open(2);
    assert!(!first.set_window_visibility(true, false, 0));
    assert!(first.next_deadline().is_none());
    assert!(first.set_window_visibility(false, true, 0));
    assert!(first.set_window_visibility(false, false, 0));
    assert_eq!(state(&mut first, &mut shown), "3");
    assert!(first.next_deadline().is_none());
    assert!(second.next_deadline().is_none());
    assert!(second.take_and_acknowledge_delta().is_none());
}

fn run_task(session: &mut Session) {
    let arm = session.next_deadline().expect("visibility change task");
    assert_eq!(
        session.wake_deadline(arm.token, 0),
        exact_android::WakeOutcome::Ran
    );
}

/// A paused Activity runs no timer, so nothing here wakes a deadline.
#[test]
fn a_paused_app_hears_that_it_was_hidden_and_shown_in_order() {
    let (mut session, mut mirror) = boot(
        r#"type Page = { visibilityState: string, hasFocus: bool }
component App:
  resource page = exactPage() as shape Page
  state heard = ""
  state left = false
  state beats = 0
  task tick mount:
    every(1000, beat)
  task leaving when page.visibilityState == "hidden" key=page.visibilityState:
    change(leave)
  task returned when left && page.visibilityState == "visible" key=page.visibilityState:
    change(comeBack)
  task unfocused when !page.hasFocus key=page.hasFocus:
    change(blurred)
  action beat:
    beats = beats + 1
  action leave:
    left = true
    heard = `${heard} hidden`
  action comeBack:
    heard = `${heard} visible`
  action blurred:
    heard = `${heard} blur`
  view:
    text(`${beats}${heard}`, testId="state")
"#,
    );
    session.set_test_clock_ms(10.);
    assert!(session.set_window_visibility(true, false, 0));
    for (focused, hidden, heard) in [
        (false, false, "0 blur"),
        (false, true, "0 blur hidden"),
        (false, false, "0 blur hidden visible"),
        (true, false, "0 blur hidden visible"),
        (false, false, "0 blur hidden visible blur"),
    ] {
        assert!(session.set_window_visibility(focused, hidden, 0));
        let shown = state(&mut session, &mut mirror);
        assert_eq!(shown, heard, "focused {focused}, hidden {hidden}");
        assert_eq!(session.next_deadline().unwrap().at_ms, 1000.);
    }
}

#[test]
fn portable_page_uses_android_before_the_first_focus_callback() {
    let (mut session, mut mirror) = boot(
        r#"type Page = { platform: string }
component App:
  resource page = exactPage() as shape Page
  view:
    text page.platform testId="state"
"#,
    );
    assert_eq!(state(&mut session, &mut mirror), "android");
    session.set_window_visibility(true, false, 0);
    assert_eq!(state(&mut session, &mut mirror), "android");
}

#[test]
fn a_pane_moves_its_columns_when_its_width_changes_at_one_url() {
    let source = r#"
type Page = { visibilityState: string }
routes nav:
  home "/" split width=320 minWidth=600:
    detail "/detail"
  notfound render=build
component App:
  resource page = exactPage() as shape Page
  state closed = false
  state wide = ""
  derive pane = closed || page.visibilityState == "hidden" ? "collapsed" : wide != "" ? wide : "none"
  action open:
    nav = push(nav, "/detail")
  action turn:
    closed = !closed
  action key(k: string):
    if k == "[":
      closed = !closed
  action type(value: string):
    wide = value
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      for visit in stack(nav) key=visit.id:
        if visit.name == "home":
          column navigationKey=`${visit.id}` navigationSplit=pane position="absolute" inset=0:
            button "Open" press=open testId="open"
        else:
          column navigationKey=`${visit.id}` position="absolute" inset=0 role="group" tabindex=0 keydown=key aria-label="Article" testId="detail":
            button "Sidebar" press=turn testId="turn"
            input value=wide input=type aria-label="Width" testId="wide"
"#;
    // Android delivers keys to a box only in a build that links their receiver.
    let source = if cfg!(all(exact_native, exact_key_routes)) {
        source.to_owned()
    } else {
        source.replace(" tabindex=0 keydown=key", "")
    };
    let plan = contract::compile(&source).unwrap().encode();
    let wide = Viewport {
        width: 1024.,
        ..viewport()
    };
    let mut session = Session::boot(&plan, 1, wide, Default::default(), FixedMeasure).unwrap();
    let mut mirror = Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let target = |mirror: &Mirror, name: &str| {
        let node = mirror.by_test_id(name).expect(name);
        (mirror.revision, node, mirror.nodes[&node].generation)
    };
    let (revision, node, generation) = target(&mirror, "open");
    assert!(session.press(revision, node, generation, 1));
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());

    // A pane's frame is relative to its column, so its width shows where the column starts.
    let width = |mirror: &Mirror| {
        let detail = mirror.by_test_id("detail").unwrap();
        mirror.nodes[&detail].frame[2]
    };
    assert_eq!(width(&mirror), 704.);
    let press = |session: &mut Session, (revision, node, generation), _: &str| {
        session.press(revision, node, generation, 1)
    };
    let edit = |session: &mut Session, (revision, node, generation), value: &str| {
        session.text(revision, node, generation, value.into(), 1)
    };
    #[cfg(all(exact_native, exact_key_routes))]
    let key = |session: &mut Session, (revision, node, generation), value: &str| {
        let kind = exact_scene::NativeEvent::Key as u32;
        session.native_event(revision, node, generation, kind, value.into(), 1)
    };
    type Send = fn(&mut Session, (u64, u32, u32), &str) -> bool;
    let steps: &[(&str, Send, &str, f32)] = &[
        ("turn", press, "", 0.),
        ("turn", press, "", 320.),
        #[cfg(all(exact_native, exact_key_routes))]
        ("detail", key, "[\nBracketLeft\nfalse\nfalse", 0.),
        #[cfg(all(exact_native, exact_key_routes))]
        ("detail", key, "[\nBracketLeft\nfalse\nfalse", 320.),
        ("wide", edit, "280", 280.),
        ("wide", edit, "", 320.),
    ];
    for &(name, send, value, left) in steps {
        let at = target(&mirror, name);
        assert!(send(&mut session, at, value), "{name} {value}");
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(width(&mirror), 1024. - left, "{name} {value}");
    }
    for (hidden, left) in [(true, 0.), (false, 320.)] {
        assert!(session.set_window_visibility(false, hidden, 0));
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(width(&mirror), 1024. - left, "hidden {hidden}");
    }
}
