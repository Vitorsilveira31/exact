use super::*;

pub(super) fn run(app: &Path, script: &str, expected: &str) {
    std::fs::write(app.join("app.test.contract"), script).unwrap();
    let out = exact_test(app, "app.test.contract");
    assert_eq!(out.text, expected, "{:?}", out.findings);
}

#[test]
fn chat_events_follow_the_subscription_clock_and_retire_with_the_reader() {
    let dir = Dir::fresh().unwrap();
    let app = &dir.0;
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.chat","name":"Chat"},
        "event_streams":{"message":{"on_open":"opened","on_event":"received","on_end":"ended"}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        r#"type Message = { text: string }
source chat() -> Message:
  url "https://chat.example/messages"
routes nav:
  tab chat "/":
    away "/away"
component Chat:
  state visible = true
  state history = ""
  state opens = 0
  state ends = 0
  state outcome = ""
  state atDeadline = ""
  state label = ""
  resource message = chat() when visible && top(nav).name == "chat" as shape Message else empty()
  derive formatted = "[" + message.text + "]"
  task later mount:
    after(100, snapshot)
  action snapshot:
    atDeadline = history
  action opened:
    opens = opens + 1
  action received:
    history = history + message.text
    label = formatted
    visible = message.text != "stop"
  action ended:
    ends = ends + 1
    outcome = failed(message) ? "failed" : "closed"
  action leave:
    nav = push(nav, "/away")
  action reconnect:
    refresh message
  view:
    column:
      text history testId="history"
      text message.text testId="latest"
      text (failed(message) ? "failed" : pending(message) ? "waiting" : "ready") testId="status"
      button "Leave" press=leave testId="leave"
      button "Reconnect" press=reconnect testId="reconnect"
"#,
    )
    .unwrap();
    run(
        app,
        r#"answer events "message" with [at 99 {"text":"Hi"}, at 100 {"text":"!"}] close at 101
test "Two chat messages":
  expect state opens == 1
  expect fetch "https://chat.example/messages" has header "Accept"
  expect text "status" == "waiting"
  clock +98
  expect text "history" == ""
  clock +1
  expect text "history" == "Hi"
  expect text "status" == "ready"
  clock +1
  expect text "history" == "Hi!"
  expect state ends == 0
  clock +10000
  expect state ends == 1
  expect state outcome == "closed"
  expect text "latest" == "!"
  expect fetch "https://chat.example/messages" times == 1
  expect no failures
test "A single advance visits each deadline, timers first":
  clock +200
  expect state atDeadline == "Hi"
  expect state label == "[!]"
  expect text "history" == "Hi!"
test "Reload drops the old reader":
  clock +99
  reload
  clock +98
  expect text "history" == ""
  clock +1
  expect text "history" == "Hi"
  expect state ends == 0
  expect fetch "https://chat.example/messages" times == 2
test "Leaving chat retires the reader":
  clock +99
  tap "leave"
  clock +200
  expect state ends == 0
  expect text "history" == "Hi"
  back
  clock +98
  expect text "history" == "Hi"
  clock +3
  expect text "history" == "HiHi!"
  expect state ends == 1
  expect fetch "https://chat.example/messages" times == 2
test "Before data":
  before data
  answer events "message" with [at 0 {"text":"Hello"}]
  expect state opens == 0
  clock data
  expect state opens == 1
  expect text "history" == "Hello"
test "A replacement rule affects only the next subscription":
  clock +99
  answer events "message" with [at 1 {"text":"B"}]
  clock +1
  expect text "history" == "Hi!"
  tap "reconnect"
  clock settle
  expect text "history" == "Hi!B"
  expect state ends == 0
  expect fetch "https://chat.example/messages" times == 2
test "Reject the second value and ignore the rest":
  answer events "message" with [at 0 {"text":"A"}, at 1 {"text":false}, at 1 {"text":"B"}]
  clock +1
  expect text "history" == "A"
  expect text "latest" == "A"
  expect text "status" == "failed"
  expect state outcome == "failed"
  expect state ends == 1
test "An explicit refresh retries a failed subscription":
  answer events "message" with [] error at 10
  clock +100
  expect state opens == 1
  expect state outcome == "failed"
  answer events "message" with [at 2 {"text":"stop"}, at 2 {"text":"late"}] close at 2
  tap "reconnect"
  clock +2
  expect state opens == 2
  expect text "history" == "stop"
  expect state ends == 1
  expect no failures
"#,
        "8 tests, 0 failed",
    );
    std::fs::write(
        app.join("app.test.contract"),
        r#"test "Unknown resource":
  answer events "typo" with []
  clock +1
"#,
    )
    .unwrap();
    let out = exact_test(app, "app.test.contract");
    assert!(
        out.findings
            .iter()
            .any(|d| d.message.contains("No stream resource named \"typo\"")),
        "{:?}",
        out.findings
    );
}

#[test]
fn a_stream_follows_its_arguments_and_shows_no_event_of_the_earlier_ones() {
    let dir = Dir::fresh().unwrap();
    let app = &dir.0;
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.rooms","name":"Rooms"},
        "event_streams":{"event":{"on_open":"opened","on_event":"record","on_end":"closed"}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        r#"type Event = { text: string }
source room(id: string, token: string) -> Event:
  url "https://chat.example/rooms/{id}"
  header "X-Token" "{token}"
  pointer "/data"
component Rooms:
  state id = "a"
  state token = "one"
  state open = true
  state log = ""
  state opens = 0
  state ends = 0
  resource event = room(id) with token when open as shape Event?
  action opened:
    opens = opens + 1
  action record:
    log = log + (match event { case some(e) => e.text, case none => "none" })
  action closed:
    ends = ends + 1
  action choose(next: string):
    id = next
  action renew:
    token = "two"
  action toggle:
    open = !open
  view:
    column:
      text (match event { case some(e) => e.text, case none => "none" }) testId="event"
      text (failed(event) ? "failed" : pending(event) ? "waiting" : "ready") testId="status"
      text (current(event) ? "current" : "old") testId="current"
      button "A" press=choose("a") testId="a"
      button "B" press=choose("b") testId="b"
      button "Renew" press=renew testId="renew"
      button "Toggle" press=toggle testId="toggle"
"#,
    )
    .unwrap();
    run(
        app,
        r#"answer events "event" with [at 1 {"data":{"text":"1"}}, at 5 {"data":{"text":"2"}}] close at 9
test "Another room":
  clock +1
  expect text "event" == "1"
  tap "b"
  expect text "event" == "none"
  expect text "status" == "waiting"
  expect text "current" == "old"
  expect fetch "https://chat.example/rooms/b" times == 1
  clock +4
  expect state log == "11"
  expect state opens == 2
  expect state ends == 0
  clock +1
  expect state log == "112"
test "There and back before the other room answers":
  clock +1
  expect text "current" == "current"
  tap "b"
  tap "a"
  expect text "event" == "none"
  expect text "status" == "waiting"
  expect text "current" == "old"
  clock +1
  expect text "event" == "1"
  expect text "current" == "current"
test "Another token for the same room":
  clock +1
  tap "renew"
  expect text "event" == "1"
  expect text "status" == "waiting"
  expect text "current" == "current"
  expect fetch "https://chat.example/rooms/a" times == 2
  clock +1
  expect state log == "11"
test "Another room behind a closed gate":
  clock +1
  tap "toggle"
  tap "b"
  expect text "event" == "none"
  tap "toggle"
  expect text "event" == "none"
  clock +1
  expect state log == "11"
"#,
        "4 tests, 0 failed",
    );
}

#[test]
fn a_dropped_connection_opens_again_after_a_growing_delay() {
    let dir = refusing_app();
    let app = &dir.0;
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.chat","name":"Chat"},
        "event_streams":{"message":{"on_open":"opened","on_event":"received","on_end":"ended","reconnect":true}}}"#,
    )
    .unwrap();
    let source = REFUSING
        .replace("  state seen", "  state opens = 0\n  state seen")
        .replace(
            "  action received",
            "  action opened:\n    opens = opens + 1\n  action received",
        );
    std::fs::write(app.join("app.contract"), &source).unwrap();
    run(
        app,
        r#"test "Two drops and an event":
  answer events "message" with [at 1 {"text":"a"}] error at 5
  clock +5
  expect text "status" == "waiting"
  expect text "current" == "current"
  expect state seen == "a"
  answer events "message" with [] close at 5
  clock +999
  expect fetch "https://chat.example/messages" times == 1
  expect state opens == 1
  clock +1
  expect fetch "https://chat.example/messages" times == 2
  expect state opens == 2
  clock +5
  answer events "message" with [at 1 {"text":"b"}] close at 2
  clock +1999
  expect fetch "https://chat.example/messages" times == 2
  clock +2
  expect text "status" == "ready"
  expect state seen == "ab"
  clock +1
  expect text "status" == "waiting"
  clock +1000
  expect fetch "https://chat.example/messages" times == 4
  expect state opens == 4
  expect state atEnd == "none"
  expect no failures
test "A connection that stayed open starts the delay again":
  answer events "message" with [] close at 30000
  clock +31000
  expect fetch "https://chat.example/messages" times == 2
  clock +31000
  expect fetch "https://chat.example/messages" times == 3
test "A refresh does not wait":
  answer events "message" with [] error at 5
  clock +5
  tap "reconnect"
  expect fetch "https://chat.example/messages" times == 2
  clock +1004
  expect fetch "https://chat.example/messages" times == 2
  clock +1
  expect fetch "https://chat.example/messages" times == 3
test "The delay doubles up to half a minute":
  answer events "message" with [] error at 1
  clock +7003
  expect fetch "https://chat.example/messages" times == 4
  clock +8000
  expect fetch "https://chat.example/messages" times == 4
  clock +1
  expect fetch "https://chat.example/messages" times == 5
  clock +16000
  expect fetch "https://chat.example/messages" times == 5
  clock +1
  expect fetch "https://chat.example/messages" times == 6
  clock +30000
  expect fetch "https://chat.example/messages" times == 6
  clock +1
  expect fetch "https://chat.example/messages" times == 7
  clock +30001
  expect fetch "https://chat.example/messages" times == 8
test "A bad value ends the stream":
  answer events "message" with [at 1 {"text":1}]
  clock +60000
  expect text "status" == "failed"
  expect state atEnd == "placeholder"
  expect fetch "https://chat.example/messages" times == 1
"#,
        "5 tests, 0 failed",
    );
    let refuses_wait = "10 / (pending(message) && current(message) ? 0 : ratio)";
    std::fs::write(
        app.join("app.contract"),
        source.replace("10 / ratio", refuses_wait),
    )
    .unwrap();
    run(
        app,
        r#"test "An app that refuses to wait ends the stream":
  answer events "message" with [at 1 {"text":"a"}] close at 2
  clock +60000
  expect text "status" == "failed"
  expect state atEnd == "current"
  expect fetch "https://chat.example/messages" times == 1
"#,
        "1 tests, 0 failed",
    );
}

/// An app with `contract` and a local module that has the stream `samples`.
pub(super) fn meter(contract: &str) -> Dir {
    let dir = Dir::fresh().unwrap();
    std::fs::create_dir_all(dir.0.join("modules/meter/apple")).unwrap();
    for (name, text) in [
        (
            "app.json",
            r#"{"app":{"id":"test.meter","name":"Meter"},"packages":["local/meter"]}"#,
        ),
        ("modules/meter/apple/Meter.swift", "struct Meter {}"),
        (
            "modules/meter/module.contract",
            "module:\n  stream samples(sensor: string): number latest-value\n",
        ),
        ("app.contract", contract),
    ] {
        std::fs::write(dir.0.join(name), text).unwrap();
    }
    dir
}

#[test]
fn a_local_module_stream_uses_the_same_schedule_and_its_own_type() {
    let dir = meter(
        r#"use samples from "local/meter"
component Meter:
  state sensor = "left"
  resource reading = samples(sensor=sensor) as shape number else empty()
  action change:
    sensor = "right"
  action retry:
    refresh reading
  view:
    column:
      text reading testId="value"
      text (failed(reading) ? "failed" : current(reading) ? "current" : "waiting") testId="status"
      button "Retry" testId="retry" press=retry
      button "Change" testId="change" press=change
"#,
    );
    let app = &dir.0;
    run(
        app,
        r#"test "A disconnected meter keeps its last reading":
  answer events "reading" with [at 0 42] error at 10
  expect text "value" == "42"
  expect text "status" == "current"
  clock +10
  expect text "value" == "42"
  expect text "status" == "failed"
  expect sent samples times == 1
  expect sent samples.0.sensor == "left"
  answer events "reading" with [at 1 43, at 2 false]
  tap "retry"
  expect sent samples times == 2
  clock +1
  expect text "status" == "current"
  clock +1
  expect text "value" == "43"
  expect text "status" == "failed"
test "Changing sensors retires pending samples and errors":
  answer events "reading" with [at 99 10, at 100 20] error at 101
  clock +99
  tap "change"
  expect sent samples times == 2
  expect sent samples.0.sensor == "right"
  clock +98
  expect text "status" == "waiting"
  clock +1
  expect text "value" == "10"
  clock +1
  expect text "value" == "20"
  clock +1
  expect text "status" == "failed"
"#,
        "2 tests, 0 failed",
    );
}

#[test]
fn a_stream_that_another_ones_event_opens_plays_its_own_schedule() {
    let dir = meter(
        r#"use samples from "local/meter"
component Meter:
  resource reading = samples(sensor="left") as shape number else empty()
  resource detail = samples(sensor="right") when reading > 1 as shape number else empty()
  view:
    column:
      text `${detail} ${failed(detail) ? "failed" : current(detail) ? "current" : "waiting"}` testId="detail"
"#,
    );
    let app = &dir.0;
    run(
        app,
        r#"test "At once":
  answer events "reading" with [at 0 2]
  answer events "detail" with [at 0 7]
  expect text "detail" == "7 current"
test "Later":
  answer events "reading" with [at 10 2, at 40 1, at 50 3]
  answer events "detail" with [at 5 7, at 30 8]
  clock +10
  expect text "detail" == "0 waiting"
  clock +5
  expect text "detail" == "7 current"
  clock +25
  expect text "detail" == "0 waiting"
  clock +15
  expect text "detail" == "7 current"
  expect sent samples times == 3
"#,
        "2 tests, 0 failed",
    );
}

#[test]
fn a_stream_that_a_released_reply_opens_plays_its_schedule() {
    let dir = meter(
        r#"use samples from "local/meter"
component Meter:
  state open = false
  mutation gate as shape string then opened
  resource detail = samples(sensor="right") when open as shape number else empty()
  action ask:
    send gate = load()
  action opened:
    open = true
  view:
    column:
      text `${detail} ${failed(detail) ? "failed" : current(detail) ? "current" : "waiting"}` testId="detail"
      button "Ask" press=ask testId="ask"
"#,
    );
    run(
        &dir.0,
        r#"test "The gate opens":
  answer source "load" with "yes"
  defer call "load"
  answer events "detail" with [at 0 7, at 10 8]
  tap "ask"
  expect text "detail" == "0 waiting"
  release call "load"
  expect text "detail" == "7 current"
  clock +10
  expect text "detail" == "8 current"
"#,
        "1 tests, 0 failed",
    );
}

#[test]
fn streams_that_open_each_other_without_end_fail_the_test() {
    let dir = meter(
        r#"use samples from "local/meter"
type Message = { text: string }
source chat() -> Message:
  url "https://chat.example/messages"
component Meter:
  state sensor = "left"
  resource reading = samples(sensor=sensor) as shape number else empty()
  resource message = chat() when current(reading) as shape Message else empty()
  action received:
    sensor = sensor == "left" ? "right" : "left"
  view:
    column:
      text sensor
      text `${reading} ${message.text}`
"#,
    );
    let app = &dir.0;
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"test.meter","name":"Meter"},"packages":["local/meter"],
        "event_streams":{"message":{"on_event":"received"}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("app.test.contract"),
        r#"test "Each opens the other":
  answer events "reading" with [at 0 1]
  answer events "message" with [at 0 {"text":"a"}]
  clock +1
test "A test after it":
  answer events "reading" with [at 0 1]
  expect state sensor == "left"
"#,
    )
    .unwrap();
    let out = exact_test(app, "app.test.contract");
    let failed = failures(&out);
    assert!(
        failed[0]
            .1
            .iter()
            .any(|why| why.contains("Streams started more than 1000 times")),
        "{failed:?}"
    );
    assert!(failed[1].1.is_empty(), "{failed:?}");
}

#[test]
fn streams_whose_open_actions_open_each_other_fail_the_test() {
    let dir = meter(
        r#"type Message = { text: string }
source left() -> Message:
  url "https://chat.example/left"
source right() -> Message:
  url "https://chat.example/right"
component Meter:
  state other = false
  resource one = left() when !other as shape Message else empty()
  resource two = right() when other as shape Message else empty()
  action opened:
    other = !other
  action received:
    other = other
  view:
    text `${one.text} ${two.text}`
"#,
    );
    let app = &dir.0;
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"test.meter","name":"Meter"},"packages":["local/meter"],
        "event_streams":{"one":{"on_open":"opened","on_event":"received"},
        "two":{"on_open":"opened","on_event":"received"}}}"#,
    )
    .unwrap();
    std::fs::write(
        app.join("app.test.contract"),
        r#"test "Each opens the other":
  answer events "one" with []
  answer events "two" with []
  clock +1
"#,
    )
    .unwrap();
    let failed = failures(&exact_test(app, "app.test.contract"));
    let limit = "Streams started more than 1000 times";
    assert!(failed[0].1[0].contains(limit), "{failed:?}");
}

/// `share` cannot be computed once `ratio` is zero, so a callback that writes zero refuses.
const REFUSING: &str = r#"type Message = { text: string }
source chat() -> Message:
  url "https://chat.example/messages"
component Chat:
  state divisor = 1
  state ratio = 1
  state seen = ""
  state atEnd = "none"
  resource message = chat() as shape Message else empty()
  derive share = 10 / ratio
  action received:
    seen = seen + message.text
    ratio = message.text == "zero" ? 0 : 1
  action ended:
    atEnd = current(message) ? "current" : "placeholder"
    ratio = divisor
  action breakEnd:
    divisor = 0
  action reconnect:
    refresh message
  view:
    column:
      text (failed(message) ? "failed" : pending(message) ? "waiting" : "ready") testId="status"
      text (current(message) ? "current" : "placeholder") testId="current"
      text seen testId="seen"
      text share testId="share"
      button "Break" press=breakEnd testId="break"
      button "Reconnect" press=reconnect testId="reconnect"
"#;

fn refusing_app() -> Dir {
    let dir = Dir::fresh().unwrap();
    std::fs::write(
        dir.0.join("app.json"),
        r#"{"app":{"id":"dev.exact.chat","name":"Chat"},
        "event_streams":{"message":{"on_event":"received","on_end":"ended"}}}"#,
    )
    .unwrap();
    std::fs::write(dir.0.join("app.contract"), REFUSING).unwrap();
    dir
}

#[test]
fn a_refusing_callback_fails_the_stream_and_the_test_goes_on() {
    let dir = refusing_app();
    let app = &dir.0;
    run(
        app,
        r#"answer events "message" with [at 1 {"text":"a"}] close at 2
test "The end callback refuses":
  tap "break"
  clock +2
  expect text "status" == "failed"
  expect state atEnd == "none"
  expect state seen == "a"
  tap "reconnect"
  clock +1
  expect text "status" == "ready"
  expect state seen == "aa"
test "The event callback refuses":
  answer events "message" with [at 1 {"text":"a"}, at 2 {"text":"zero"}, at 3 {"text":"late"}]
  clock +5
  expect text "status" == "failed"
  expect text "current" == "current"
  expect state seen == "a"
  expect state atEnd == "current"
test "Both callbacks refuse":
  answer events "message" with [at 2 {"text":"zero"}]
  tap "break"
  clock +2
  expect text "status" == "failed"
  expect text "current" == "placeholder"
  expect state atEnd == "none"
"#,
        "3 tests, 0 failed",
    );
    std::fs::write(
        app.join("app.test.contract"),
        r#"answer events "message" with [at 1 {"text":"a"}] close at 2
test "end":
  tap "break"
  clock +2
  expect no failures
test "event":
  answer events "message" with [at 1 {"text":"zero"}]
  clock +1
  expect no failures
test "both":
  answer events "message" with [at 1 {"text":"zero"}]
  tap "break"
  clock +1
  expect no failures
test "value":
  answer events "message" with [at 1 {"text":1}]
  clock +1
  expect no failures
test "arranged":
  answer events "message" with [] error at 1
  clock +1
  expect no failures
"#,
    )
    .unwrap();
    let out = exact_test(app, "app.test.contract");
    let rows = failures(&out);
    let counts: Vec<_> = rows.iter().map(|(_, why)| why.len()).collect();
    assert_eq!(counts, [1, 1, 2, 1, 0], "{rows:?}");
    for (_, why) in &rows[..3] {
        assert!(
            why.iter()
                .all(|w| w.contains("turn ") && w.contains("NonFiniteValue")),
            "{why:?}"
        );
    }
    assert!(rows[3].1[0].contains("resource message failed"), "{rows:?}");
}

#[test]
fn a_refused_stream_turn_reopens_from_the_journal() {
    let dir = refusing_app();
    let mode = CompileMode::Authored;
    let tests = parse(
        &dir.0,
        r#"test "refused end"
  answer events "message" with [at 1 {"text":"zero"}] close at 2
  tap "break"
  clock +2
"#,
        mode,
    )
    .unwrap();
    super::run(
        &dir.0,
        crate::built_carrier(),
        &tests[0],
        mode,
        |client, result| {
            assert!(result.failures.is_empty(), "{result:?}");
            let turns = recorded(client, Range::Since(None))?;
            let refused = |turns: &[Recorded]| {
                (turns.iter())
                    .filter(|t| matches!(t.commit, Commit::Refused { .. }))
                    .count()
            };
            assert_eq!(refused(&turns), 2);
            call(client, Op::Reopen(turns.last().unwrap().checkpoint.clone()))?;
            assert_eq!(refused(&recorded(client, Range::Since(None))?), 2);
            Ok(())
        },
    )
    .unwrap();
}

#[test]
fn a_close_before_any_event_leaves_the_placeholder() {
    let dir = refusing_app();
    run(
        &dir.0,
        r#"test "Nothing arrived":
  answer events "message" with [] close at 10
  expect text "status" == "waiting"
  clock +10
  expect text "status" == "ready"
  expect text "current" == "placeholder"
  expect state atEnd == "placeholder"
  expect no failures
test "A failure keeps the last event current":
  answer events "message" with [at 1 {"text":"a"}] error at 2
  clock +2
  expect text "status" == "failed"
  expect text "current" == "current"
  expect state atEnd == "current"
  tap "reconnect"
  expect text "current" == "current"
"#,
        "2 tests, 0 failed",
    );
}

#[test]
fn a_callback_that_refreshes_is_refused() {
    let dir = refusing_app();
    let app = &dir.0;
    let source = REFUSING.replace("    ratio = divisor\n", "    refresh message\n");
    std::fs::write(app.join("app.contract"), source).unwrap();
    std::fs::write(
        app.join("app.test.contract"),
        "test \"open\":\n  expect state seen == \"\"\n",
    )
    .unwrap();
    let out = exact_test(app, "app.test.contract");
    let text = format!("{} {:?}", out.text, out.findings);
    assert!(text.contains("never refresh"), "{text}");
}

#[test]
fn a_real_clock_step_keeps_its_slices_beside_a_stream() {
    let dir = refusing_app();
    let mode = CompileMode::Authored;
    let tests = parse(
        &dir.0,
        "test \"open\"\n  answer events \"message\" with [at 10 {\"text\":\"a\"}, at 60 {\"text\":\"b\"}]\n  clock +50 real\n  expect state seen == \"a\"\n  clock +10 real\n  expect state seen == \"ab\"\n",
        mode,
    )
    .unwrap();
    super::run(
        &dir.0,
        crate::built_carrier(),
        &tests[0],
        mode,
        |client, result| {
            assert!(result.failures.is_empty(), "{result:?}");
            let Answer::Turns(turns) = call(client, Op::Turns(0))? else {
                panic!("the session did not list its turns");
            };
            let slices: Vec<f64> = (turns.iter())
                .filter_map(|turn| match &turn.cause {
                    exact_engine_api::Cause::Event(Event::Clock { by_ms }) => *by_ms,
                    _ => None,
                })
                .collect();
            assert_eq!(slices, [50., 10.]);
            Ok(())
        },
    )
    .unwrap();
}

#[test]
fn lossless_tasks_observe_each_packet_before_the_error() {
    let dir = meter(
        r#"use samples, Packet from "local/meter"
component App:
  resource packet = samples() as shape Packet
  state log = ""
  task collect when current(packet) key=packet.seq:
    change(record)
  action record:
    log = log + packet.hex
  action reconnect:
    refresh packet
  view:
    column:
      text log testId="log"
      text (failed(packet) ? "Disconnected" : "Receiving") testId="status"
      button "Reconnect" testId="again" press=reconnect
"#,
    );
    std::fs::write(
        dir.0.join("modules/meter/module.contract"),
        r#"type Packet = { seq: int, hex: string }
module:
  stream samples: Packet lossless(32)
"#,
    )
    .unwrap();
    let script = r#"test "Burst then disconnect":
  answer events "packet" with [at 1 {"seq":1,"hex":"0048"}, at 1 {"seq":2,"hex":"0048"}, at 1 {"seq":3,"hex":"0049"}] error at 1
  clock +1
  clock settle
  expect text "log" == "004800480049"
  expect text "status" == "Disconnected"
  answer events "packet" with [at 1 {"seq":1,"hex":"004A"}]
  tap "again"
  clock +1
  clock settle
  expect text "log" == "004800480049004A"
  expect sent samples times == 2
"#;
    let path = dir.0.join("app.test.contract");
    std::fs::write(&path, script).unwrap();
    let mut request = request(&dir.0, "app.test.contract");
    let targets = ["ios", "android", "web"].map(String::from).to_vec();
    request.args = [("target", Some(exact_op::Arg::Strings(targets)))].into();
    let out = crate::cli::authored_test(&request);
    assert_eq!(
        out.text, "ios: 1 tests, 0 failed\nandroid: 1 tests, 0 failed\nweb: 1 tests, 0 failed",
        "{:?}",
        out.findings
    );

    let mode = CompileMode::Authored;
    let tests = parse(&dir.0, script, mode).unwrap();
    super::run(
        &dir.0,
        crate::built_carrier(),
        &tests[0],
        mode,
        |client, result| {
            assert!(result.failures.is_empty(), "{result:?}");
            let after = client.checkpoint();
            assert!(matches!(
                call(client, Op::Reopen(after.clone()))?,
                Answer::Url(_)
            ));
            assert_eq!(client.checkpoint(), after);
            Ok(())
        },
    )
    .unwrap();

    let last_only = script.replace(
        r#"at 1 {"seq":1,"hex":"0048"}, at 1 {"seq":2,"hex":"0048"}, "#,
        "",
    );
    std::fs::write(path, last_only).unwrap();
    let seeded = exact_test(&dir.0, "app.test.contract");
    let failure = &failures(&seeded)[0].1[0];
    assert!(
        failure.contains("004800480049") && failure.contains(r#""0049""#),
        "{failure}"
    );
}
