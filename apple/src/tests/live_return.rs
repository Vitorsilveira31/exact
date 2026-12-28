//! The app returns to the front while a `live` read waits (LLP 1016.004 D5).
use super::*;
use std::{cell::Cell, rc::Rc};

type Asked = exact_engine_api::Work<exact_core_engine::Capability>;

/// The app at its first ask, and its clock.
fn app() -> (Session, Rc<Cell<f64>>) {
    let plan = contract::compile(
        r#"source title() -> string:
  url "https://rooms.example/title"
  live
component App:
  resource room = title()
  view:
    text room
"#,
    )
    .unwrap();
    let mut session =
        Session::boot::<false>(&plan.encode(), 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let now = Rc::new(Cell::new(50_000.));
    let clock = now.clone();
    let loaded = session.engine().unwrap();
    let live = loaded.engine.live_clock(Box::new(move || clock.get()));
    assert_eq!(live, Verdict::Accepted);
    loaded.open("/").unwrap();
    presented(&mut session);
    (session, now)
}

/// The ask made at the end of the next `wait` milliseconds, if there is one.
fn ask(session: &mut Session, now: &Cell<f64>, wait: f64) -> Option<Asked> {
    now.set(now.get() + wait);
    let engine = &mut session.engine().unwrap().engine;
    let mut work = engine.take_work();
    if work.is_empty() {
        let arm = engine.armed_deadline().unwrap();
        assert_eq!(engine.post_deadline(arm, now.get()), Verdict::Queued);
        assert!(session.run(), "{}", session.error);
        work = session.engine().unwrap().engine.take_work();
    }
    work.pop()
}

fn go_away(session: &mut Session) {
    let raw = (session as *mut Session).cast();
    assert_eq!(
        unsafe { crate::page::exact_session_window_visibility(raw, false, true) },
        1
    );
}

fn come_back(session: &mut Session) {
    let raw = (session as *mut Session).cast();
    assert_eq!(
        unsafe { crate::page::exact_session_window_visibility(raw, false, false) },
        1
    );
}

#[test]
fn a_return_to_the_app_asks_at_once_for_a_live_read_that_failed() {
    let (mut session, now) = app();
    for wait in [0., 1000., 2000., 4000., 8000.] {
        let lost = ask(&mut session, &now, wait).expect("one ask");
        let reply = Reply::Failed {
            kind: exact_engine_api::FailureKind::Network,
            message: "offline".into(),
        };
        let engine = &mut session.engine().unwrap().engine;
        assert_eq!(engine.deliver(&lost.capability, reply), Verdict::Accepted);
    }
    go_away(&mut session);
    come_back(&mut session);
    assert!(ask(&mut session, &now, 0.).is_some(), "no 16 s wait");
}

#[test]
fn a_return_to_the_app_replaces_an_ask_that_the_server_held() {
    let (mut session, now) = app();
    let first = ask(&mut session, &now, 0.).expect("the first load");
    let reply = Reply::Response {
        status: 200,
        headers: vec![("ETag".into(), "\"1\"".into())],
        body: b"\"one\"".to_vec(),
    };
    let engine = &mut session.engine().unwrap().engine;
    assert_eq!(engine.deliver(&first.capability, reply), Verdict::Accepted);
    presented(&mut session);
    let held = ask(&mut session, &now, 1000.).expect("one ask");
    assert_eq!(
        held.headers.last(),
        Some(&("Prefer".into(), "wait=7".into()))
    );
    go_away(&mut session);
    let engine = &mut session.engine().unwrap().engine;
    assert_eq!(engine.take_cancelled(), [held.capability.ticket()]);
    now.set(now.get() + 60_000.);
    assert!(session.engine().unwrap().engine.take_work().is_empty());
    come_back(&mut session);
    assert!(ask(&mut session, &now, 0.).is_some(), "it asks again");
}
