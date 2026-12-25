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

fn come_back(session: &mut Session) {
    let raw = (session as *mut Session).cast();
    assert!(unsafe { core_product::exact_session_refresh_wall_clock(raw) });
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
    now.set(now.get() + 60_000.);
    come_back(&mut session);
    let engine = &mut session.engine().unwrap().engine;
    assert_eq!(engine.take_cancelled(), [held.capability.ticket()]);
    assert!(ask(&mut session, &now, 0.).is_some(), "the old one is gone");
}
