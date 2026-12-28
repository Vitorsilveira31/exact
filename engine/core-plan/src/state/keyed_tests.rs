//! Parallel sends that each carry a local key: which rows wait, and which row a failure names.
use super::door_tests::{boot, press};
use super::*;
use exact_core_data::{Capability, Failure};

const ARCHIVE: &str = r#"type Reply = { ok: bool }

source archive(id: string) -> Reply:
  url "https://door.example/archive"
  method "POST"
  body json

source named(id: string) -> Reply:
  url "https://door.example/named"
  method "POST"
  header "X-Id" "{id}"

component App:
  state log = ""
  state rows = ["a", "b"]
  mutation archived as shape Reply parallel on failed(e, id):
    log = `${log}[${id}:${e.message}]`
  action remove(id: string):
    send archived = archive(id) key=id
  action hide:
    rows = ["b"]
  action clear:
    archived = none
  action refused:
    send archived = named("bad\nid") key="bad\nid"
  view:
    column:
      button "Hide" press=hide testId="hide"
      button "Clear" press=clear testId="clear"
      button "Refused" press=refused testId="refused"
      text `any ${pending(archived)} failed ${failed(archived)}`
      text log
      for id in rows key=id:
        button press=remove(id) testId=id:
          text `${id} ${pending(archived, id) ? "Saving" : "Archive"}`
"#;

fn session(source: &str) -> Session {
    let compiled = contract::compile(source).unwrap_or_else(|e| panic!("{e}"));
    boot(&Plan::decode(&compiled.encode()).unwrap())
}

fn send(s: &mut Session, name: &str) -> Capability {
    press(s, name);
    let mut sent = s.take_http();
    assert_eq!(sent.len(), 1, "{name}");
    let sent = sent.pop().unwrap();
    let body = format!(r#"{{"id":"{name}"}}"#);
    assert_eq!(sent.work.request.body, body.as_bytes());
    sent.capability
}

fn succeed(s: &mut Session, cap: Capability) {
    let value = s.decode_http(cap, br#"{"ok":true}"#).unwrap();
    s.settle_work(cap, Some(value)).unwrap();
}

fn fail(s: &mut Session, cap: Capability, message: &str) {
    let failure = Err(Failure::new("offline", message, ""));
    s.deliver_answer_at(cap, failure, None).unwrap();
}

fn texts(s: &Session) -> Vec<String> {
    let reader = s.reader();
    (0..)
        .map_while(|at| reader.node_at(at))
        .map(|node| node.text.try_string().unwrap())
        .collect()
}

#[track_caller]
fn shows(s: &Session, expected: &[&str]) {
    let shown = texts(s);
    for text in expected {
        assert!(shown.iter().any(|t| t == text), "{text:?} in {shown:?}");
    }
}

#[test]
fn the_row_that_answers_stops_waiting_and_the_other_reports_its_failure() {
    let mut s = session(ARCHIVE);
    let a = send(&mut s, "a");
    let b = send(&mut s, "b");
    shows(&s, &["any true failed false", "a Saving", "b Saving"]);
    succeed(&mut s, b);
    shows(&s, &["any true failed false", "a Saving", "b Archive"]);
    press(&mut s, "hide");
    fail(&mut s, a, "offline");
    // B was sent later, so its answer decides the shared status.
    shows(&s, &["any false failed false", "[a:offline]", "b Archive"]);
}

/// Two drafts that stay visible until the revision that each write returned.
const REVISIONS: &str = r#"component App:
  state log = ""
  state rows = ["a", "b"]
  mutation saved as shape number parallel then landed
  action save(id: string):
    send saved = store(id) key=id
  action landed(revision, id):
    log = `${log}[${id}:${revision.toFixed(0)}]`
  action hide:
    rows = ["b"]
  view:
    column:
      button "Hide" press=hide testId="hide"
      text (saved == none ? "no answer" : `latest ${(saved ?? 0).toFixed(0)}`)
      text log
      for id in rows key=id:
        button press=save(id) testId=id:
          text `${id} ${pending(saved, id) ? "Saving" : "Saved"}`
"#;

fn call(s: &mut Session, name: &str) -> Capability {
    press(s, name);
    let sent = s.take_calls();
    assert_eq!(sent.len(), 1, "{name}");
    sent[0].capability
}

#[test]
fn each_reply_runs_then_once_with_its_key_in_the_order_of_acceptance() {
    let mut s = session(REVISIONS);
    let a = call(&mut s, "a");
    let b = call(&mut s, "b");
    let answer = |s: &mut Session, cap, revision| {
        s.deliver_answer_unlanded(cap, Ok(Value::Number(revision)), None)
    };
    answer(&mut s, b, 41.).unwrap();
    press(&mut s, "hide");
    answer(&mut s, a, 42.).unwrap();
    assert!(answer(&mut s, a, 43.).is_err());
    // The slot keeps the reply to the later send, so only the action hears of A's.
    shows(&s, &["latest 41"]);
    s.run_due().unwrap();
    shows(&s, &["[b:41]"]);
    s.run_due().unwrap();
    shows(&s, &["[b:41][a:42]", "latest 41"]);
    assert_eq!(s.due(), None);
}

#[test]
fn replies_and_failures_that_wait_together_keep_their_order() {
    let source = REVISIONS.replace(
        "then landed",
        "then landed on failed(e, id):\n    log = `${log}[${id}:${e.message}]`",
    );
    for (source, expected) in [
        (source.as_str(), "[b:lost][a:42]"),
        // A failure that no handler hears leaves the reply after it in place.
        (REVISIONS, "[a:42]"),
    ] {
        let mut s = session(source);
        let a = call(&mut s, "a");
        let b = call(&mut s, "b");
        let lost = Err(Failure::new("offline", "lost", ""));
        s.deliver_answer_unlanded(b, lost, None).unwrap();
        s.deliver_answer_unlanded(a, Ok(Value::Number(42.)), None)
            .unwrap();
        while s.due().is_some() {
            s.run_due().unwrap();
        }
        shows(&s, &[expected]);
    }
}

#[test]
fn a_component_receives_its_own_replies_until_it_leaves() {
    let mut s = session(
        r#"component App:
  state shown = true
  state log = ""
  action toggle:
    shown = !shown
  action note(text: string):
    log = log + text
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      text `log ${log}`
      if shown:
        for id in ["a", "b"] key=id:
          Row(id=id, note=note)
component Row(id: string, note: action(string)):
  mutation saved as shape number parallel then landed
  action save:
    send saved = store(id) key=id
  action landed(revision, key):
    note(`[${id}${key}:${revision.toFixed(0)}]`)
  view:
    button "Save" press=save testId=id
"#,
    );
    let a = call(&mut s, "a");
    let b = call(&mut s, "b");
    s.settle_work(b, Some(Value::Number(41.))).unwrap();
    shows(&s, &["log [bb:41]"]);
    press(&mut s, "toggle");
    s.settle_work(a, Some(Value::Number(42.))).unwrap();
    shows(&s, &["log [bb:41]"]);
    assert_eq!(s.due(), None);
}

#[test]
fn two_sends_of_one_key_wait_for_the_last_and_report_in_the_order_of_their_failures() {
    let mut s = session(ARCHIVE);
    let first = send(&mut s, "a");
    let second = send(&mut s, "a");
    let b = send(&mut s, "b");
    fail(&mut s, second, "second");
    shows(&s, &["a Saving", "[a:second]"]);
    fail(&mut s, b, "third");
    shows(&s, &["a Saving", "b Archive"]);
    fail(&mut s, first, "first");
    shows(&s, &["a Archive", "[a:second][b:third][a:first]"]);
}

#[test]
fn failures_that_wait_together_keep_their_own_keys() {
    let mut s = session(ARCHIVE);
    let a = send(&mut s, "a");
    let b = send(&mut s, "b");
    for (cap, message) in [(b, "one"), (a, "two")] {
        let failure = Err(Failure::new("offline", message, ""));
        s.deliver_answer_unlanded(cap, failure, None).unwrap();
    }
    shows(&s, &["any false failed true", "a Archive", "b Archive"]);
    s.run_due().unwrap();
    shows(&s, &["[b:one]"]);
    s.run_due().unwrap();
    shows(&s, &["[b:one][a:two]"]);
    assert_eq!(s.due(), None);
}

#[test]
fn a_request_that_cannot_be_built_reports_its_key_and_leaves_no_row_waiting() {
    let mut s = session(ARCHIVE);
    let a = send(&mut s, "a");
    press(&mut s, "refused");
    assert!(s.take_http().is_empty());
    s.run_due().unwrap();
    let log = texts(&s).into_iter().find(|t| t.starts_with('[')).unwrap();
    assert!(log.starts_with("[bad\nid:"), "{log}");
    shows(&s, &["a Saving", "any true failed true"]);
    succeed(&mut s, a);
    shows(&s, &["a Archive", "any false failed true"]);
}

#[test]
fn clearing_the_status_leaves_each_send_and_a_retry_reuses_its_key() {
    let mut s = session(ARCHIVE);
    let a = send(&mut s, "a");
    press(&mut s, "clear");
    shows(&s, &["a Saving", "any true failed false"]);
    fail(&mut s, a, "offline");
    shows(&s, &["a Archive", "any false failed true"]);
    let retry = send(&mut s, "a");
    shows(&s, &["a Saving", "b Archive"]);
    succeed(&mut s, retry);
    shows(&s, &["a Archive", "[a:offline]", "any false failed false"]);
}

#[test]
fn a_refused_turn_leaves_no_key_waiting() {
    let mut s = session(ARCHIVE);
    let sent: Vec<_> = (0..64).map(|_| send(&mut s, "a")).collect();
    let b = s.target("b").unwrap();
    assert!(s.dispatch(b, EventKind::Press, None).is_err());
    assert!(s.take_http().is_empty());
    shows(&s, &["a Saving", "b Archive"]);
    for cap in sent {
        succeed(&mut s, cap);
    }
    shows(&s, &["a Archive", "any false failed false"]);
}

#[test]
fn each_mounted_row_tracks_its_own_keys_and_forgets_them_when_it_leaves() {
    let mut s = session(
        r#"component App:
  state shown = true
  action toggle:
    shown = !shown
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      if shown:
        for id in ["a", "b"] key=id:
          Row(id=id)
component Row(id: string):
  state error = ""
  mutation saved as shape number parallel on failed(e, part):
    error = part + e.message
  action save(part: number):
    send saved = store(part) key=(id + part.toString())
  view:
    column:
      button "One" press=save(1) testId=(id + "1")
      button "Two" press=save(2) testId=(id + "2")
      text `${id} ${pending(saved)} ${pending(saved, id + "1")} ${pending(saved, id + "2")} ${error}`
"#,
    );
    let call = |s: &mut Session, name| {
        press(s, name);
        s.take_calls().pop().unwrap().capability
    };
    let one = call(&mut s, "a1");
    let two = call(&mut s, "a2");
    let other = call(&mut s, "b1");
    shows(&s, &["a true true true ", "b true true false "]);
    s.settle_work(two, Some(Value::Number(1.))).unwrap();
    shows(&s, &["a true true false ", "b true true false "]);
    fail(&mut s, one, "!");
    shows(&s, &["a false false false a1!", "b true true false "]);
    press(&mut s, "toggle");
    fail(&mut s, other, "late");
    assert_eq!(s.due(), None);
    press(&mut s, "toggle");
    shows(&s, &["a false false false ", "b false false false "]);
}
