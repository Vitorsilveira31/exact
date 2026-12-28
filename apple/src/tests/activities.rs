//! ActivityKit tokens and activity sends (LLP 1126.001 WP9).
use super::*;
use serde_json::{json, Value as Json};

const SOURCE: &str = r#"type PushStart = { kind: string, generation: string, shape: string }
type Activities = { linked: bool, pushToStartToken: string?, pushToStartActivities: PushStart[] }
component App:
  resource activities = exactActivities() as shape Activities
  derive first = match first(activities.pushToStartActivities) { case some(a) => a.kind, case none => "nothing" }
  view:
    text `${activities.pushToStartToken ?? "none"} ${first} ${activities.linked}`
"#;

fn send(session: &mut Session, token: &str) -> i32 {
    let json = format!(
        r#"{{"activities":[],"frequentPushesEnabled":true,"pushToStartActivities":[{{"kind":"fast","generation":"g","shape":"s"}}],"pushToStartToken":{token}}}"#
    );
    let raw = (session as *mut Session).cast();
    unsafe { crate::activities::exact_session_activities(raw, json.as_ptr(), json.len()) }
}

fn text(session: &mut Session) -> String {
    let shown = presented(session);
    String::from_utf8(shown.utf8.clone()).unwrap()
}

#[test]
fn a_new_push_start_token_reaches_an_open_app_and_one_from_before_its_first_frame() {
    let plan = contract::compile(SOURCE).unwrap().encode();
    let boot = || Session::boot::<false>(&plan, 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let mut silent = boot();
    silent.engine().unwrap().open("/").unwrap();
    assert_eq!(text(&mut silent), "none nothing false");

    let mut session = boot();
    assert_eq!(send(&mut session, "null"), 0, "nothing to take yet");
    session.engine().unwrap().open("/").unwrap();
    assert_eq!(text(&mut session), "none fast true");
    for (token, shown) in [(r#""a1""#, "a1 fast true"), (r#""b2""#, "b2 fast true")] {
        assert_eq!(send(&mut session, token), 1);
        assert_eq!(text(&mut session), shown);
        assert_eq!(send(&mut session, token), 0, "nothing changed");
    }
}

#[test]
fn the_push_token_of_a_running_activity_reaches_the_app() {
    let source = r#"type Running = { id: string, token: string? }
type Activities = { activities: Running[] }
component App:
  resource activities = exactActivities() as shape Activities
  derive running = first(activities.activities)
  view:
    text match running { case some(a) => `${a.id} ${a.token ?? "none"}`, case none => "idle" }
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 1, 390., 700., 17., Box::new(Measured)).unwrap();
    session.engine().unwrap().open("/").unwrap();
    for (token, shown) in [
        ("null", "one none"),
        (r#""a1""#, "one a1"),
        (r#""b2""#, "one b2"),
    ] {
        let json = format!(
            r#"{{"activities":[{{"id":"one","kind":"fast","state":"{{}}","activityState":"active","token":{token}}}],"frequentPushesEnabled":true,"pushToStartActivities":[],"pushToStartToken":null}}"#
        );
        let raw = (&raw mut session).cast();
        let changed =
            unsafe { crate::activities::exact_session_activities(raw, json.as_ptr(), json.len()) };
        assert_eq!((changed, &*text(&mut session)), (1, shown));
    }
}

fn sends(session: &mut Session) -> Json {
    let (mut text, mut size) = (std::ptr::null(), 0);
    let raw = (session as *mut Session).cast();
    let any = unsafe {
        crate::activities::exact_session_activity_sends(raw, &raw mut text, &raw mut size)
    };
    let text = any.then(|| unsafe { std::slice::from_raw_parts(text, size) });
    text.map_or(Json::Null, |text| serde_json::from_slice(text).unwrap())
}

fn answer(session: &mut Session, ticket: &Json, done: bool, text: &str) -> bool {
    let raw = (session as *mut Session).cast();
    let ticket = ticket.as_str().unwrap().parse().unwrap();
    unsafe {
        crate::activities::exact_session_activity_answer(
            raw,
            ticket,
            done,
            text.as_ptr(),
            text.len(),
        )
    }
}

#[test]
fn a_send_goes_to_activitykit_with_named_fields_and_takes_its_answer() {
    let source = r#"type Fast = { endsAt: number, note: string? }
type Started = { id: string }
component App:
  state id = ""
  mutation sent as shape Started then keep
  derive why = match failure(sent) { case some(f) => `${f.code}: ${f.message}`, case none => "fine" }
  action keep:
    id = match sent { case some(s) => s.id, case none => "none" }
  action start:
    send sent = startActivity("fast", Fast(endsAt=5, note=none))
  action change:
    send sent = updateActivity(id, Fast(endsAt=6, note=some("late")), some("Late"), some(9))
  action badStart:
    send sent = startActivity("fast", Fast(endsAt=0 / 0, note=none))
  action badChange:
    send sent = updateActivity(id, Fast(endsAt=1 / 0, note=none))
  action stop:
    send sent = endActivity(id, Fast(endsAt=6, note=none), "immediate")
  view:
    column:
      button "Start" press=start testId="start"
      button "Change" press=change testId="change"
      button "Bad start" press=badStart testId="badStart"
      button "Bad change" press=badChange testId="badChange"
      button "Stop" press=stop testId="stop"
      text `${id} ${why}`
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 1, 390., 700., 17., Box::new(Measured)).unwrap();
    session.engine().unwrap().open("/").unwrap();
    presented(&mut session);
    let mut send = |button: &str, done: bool, answered: &str| {
        assert_eq!(sends(&mut session), Json::Null);
        assert_eq!(pressed(&mut session, button), Verdict::Accepted);
        let mut rows = sends(&mut session);
        let mut row = std::mem::take(rows[0].as_array_mut().unwrap());
        assert!(answer(&mut session, &row.remove(0), done, answered));
        (Json::Array(row), text(&mut session))
    };
    let (_, shown) = send("start", false, "unknown");
    assert!(
        shown.contains("unknown: no activity matches this kind or id"),
        "{shown}"
    );
    let encoding = |(row, shown): (Json, String)| {
        assert_eq!(row, json!(["encoding"]));
        assert!(
            shown.contains("encoding: the activity attributes or state"),
            "{shown}"
        );
    };
    encoding(send("badStart", false, "encoding"));
    let (started, shown) = send("start", true, "a1");
    let fast = json!({"endsAt": 5.0, "note": null});
    assert_eq!(started, json!(["startActivity", "Fast", "fast", fast]));
    assert!(shown.contains("a1 fine"), "{shown}");
    encoding(send("badChange", false, "encoding"));
    let (changed, shown) = send("change", false, "denied");
    let late = json!({"endsAt": 6.0, "note": "late"});
    assert_eq!(
        changed,
        json!(["updateActivity", "Fast", "a1", late, "Late", 9.0])
    );
    assert!(shown.contains("denied: Live Activities are off"), "{shown}");
    let (stopped, shown) = send("stop", true, "a1");
    let last = json!({"endsAt": 6.0, "note": null});
    assert_eq!(
        stopped,
        json!(["endActivity", "Fast", "a1", last, "immediate"])
    );
    assert!(shown.contains("a1 fine"), "{shown}");
}

/// An app at the limit of its activities ends one before it starts the next.
#[test]
fn the_sends_of_one_turn_keep_their_order() {
    let source = r#"type Fast = { endsAt: number }
type Started = { id: string }
component App:
  mutation ended as shape Started
  mutation started as shape Started
  action next:
    send ended = endActivity("a1", Fast(endsAt=5), "immediate")
    send started = startActivity("fast", Fast(endsAt=6))
  view:
    button "Next" press=next testId="next"
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 1, 390., 700., 17., Box::new(Measured)).unwrap();
    session.engine().unwrap().open("/").unwrap();
    presented(&mut session);
    assert_eq!(pressed(&mut session, "next"), Verdict::Accepted);
    let rows = sends(&mut session);
    assert_eq!([&rows[0][1], &rows[1][1]], ["endActivity", "startActivity"]);
}
