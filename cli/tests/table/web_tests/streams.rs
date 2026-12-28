//! `answer events` for the streams of a page, in the browser and without one.
use super::{run, wrong_lines_fail, BOTH};

const APP: &str = r#"type Said = { text: string }
source follow(room: string) -> Said:
  URL
component App:
  state room = "a"
  state live = true
  state log = ""
  state opens = 0
  state ends = 0
  resource line = follow(room) when live as shape Said?
  action opened:
    opens = opens + 1
  action heard:
    log = log + (match line { case some(l) => l.text, case none => "" })
  action over:
    ends = ends + 1
  action toggle:
    live = !live
  action move:
    room = "b"
  view:
    column:
      text log testId="log"
      text `${opens} ${ends}` testId="turns"
      text (failed(line) ? "failed" : pending(line) ? "waiting" : "ready") testId="line"
      button "Toggle" press=toggle testId="toggle"
      button "Move" press=move testId="move"
"#;

const SUITE: &str = r#"answer events "line" with [at 99 {"text":"a"}, at 100 {"text":"b"}] close at 101
test "each event at its time":
  expect text "line" == "waiting"
  expect text "turns" == "1 0"
  clock +99
  expect text "log" == "a"
  expect text "line" == "ready"
  clock +1
  expect text "log" == "ab"
  expect text "turns" == "1 0"
  clock +1
  expect text "turns" == "1 1"
  expect no failures
  expect text "log" == "x" // wrong
test "a reader that leaves gets no later event":
  clock +99
  expect text "log" == "a"
  tap "toggle"
  clock +50
  expect text "log" == "a"
  expect text "turns" == "1 0"
  tap "toggle"
  clock +98
  expect text "log" == "a"
  clock +1
  expect text "log" == "aa"
  expect text "log" == "x" // wrong
test "another room starts the list again":
  clock +99
  answer events "line" with [at 0 {"text":"c"}, at 0 {"text":"d"}, at 5 {"text":"e"}]
  expect text "log" == "a"
  tap "move"
  expect text "log" == "acd"
  clock +5
  expect text "log" == "acde"
  clock +50000
  expect text "turns" == "2 0"
  expect text "log" == "x" // wrong
test "a broken connection":
  answer events "line" with [at 1 {"text":"a"}] error at 2
  clock +2
  expect text "line" == "failed"
  expect text "turns" == "1 1"
  answer events "line" with []
  expect no failures
  expect text "log" == "x" // wrong
test "a value of another type":
  answer events "line" with [at 1 {"text":1}, at 2 {"text":"b"}]
  clock +2
  expect text "line" == "failed"
  expect text "log" == ""
  expect text "turns" == "1 1"
  expect no failures // wrong
test "the first events wait":
  answer events "line" with [at 0 {"text":"a"}, at 10 {"text":"b"}]
  before data
  expect text "line" == "waiting"
  expect text "log" == ""
  clock data
  expect text "log" == "a"
  clock +10
  expect text "log" == "ab"
  expect text "log" == "x" // wrong
test "a connection that breaks at once":
  answer events "line" with [at 0 {"text":"a"}] error at 0
  expect text "log" == "a"
  expect text "line" == "failed"
  expect text "log" == "x" // wrong
test "one step passes all that waits":
  answer events "line" with [at 0 {"text":"a"}, at 10 {"text":"b"}] error at 20
  before data
  clock +2000
  expect text "log" == "ab"
  expect text "line" == "failed"
  expect text "turns" == "1 1"
  expect text "log" == "x" // wrong
test "a name that reads no stream":
  answer events "lines" with [] // wrong
"#;

const AGAIN: &str = r#"test "a connection that drops":
  answer events "line" with [at 0 {"text":"a"}] error at 10
  expect text "log" == "a"
  clock +10
  expect text "line" == "waiting"
  clock +999
  expect text "log" == "a"
  answer events "line" with [] close at 29999
  clock +1
  expect text "turns" == "2 0"
  clock +29999
  answer events "line" with [] close at 30000
  clock +1999
  expect text "turns" == "2 0"
  clock +1
  expect text "turns" == "3 0"
  clock +30000
  clock +999
  expect text "turns" == "3 0"
  clock +1
  expect text "turns" == "4 0"
  expect no failures
  expect text "log" == "x" // wrong
test "one step passes a connection that waits":
  answer events "line" with [at 0 {"text":"a"}, at 10 {"text":"b"}] error at 20
  before data
  clock +2000
  expect text "log" == "abab"
  expect text "turns" == "2 0"
  expect text "log" == "x" // wrong
"#;

fn check(commands: &[&str], source: &str, grant: &str, reconnect: bool, suite: &str) {
    let manifest = serde_json::json!({
        "app":{"id":"example.test","name":"Test"},"grants":[grant],
        "event_streams":{"line":{"on_open":"opened","on_event":"heard","on_end":"over",
            "idle_ms":100_000,"reconnect":reconnect}}});
    let app = APP.replace("URL", source);
    wrong_lines_fail(commands, &manifest.to_string(), &app, "", suite);
}

const EVENTS: &str = r#"url "https://api.test/{room}""#;
const LINES: &str = "url \"https://api.test/{room}\"\n  header \"Accept\" \"application/x-ndjson\"";
const SOCKET: &str = r#"url "wss://api.test/{room}""#;
const HTTPS: &str = "net.fetch https://api.test";
const WSS: &str = "net.websocket wss://api.test";

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn seeded_web_server_events_match_the_hostless_driver() {
    check(BOTH, EVENTS, HTTPS, false, SUITE);
    check(BOTH, EVENTS, HTTPS, true, AGAIN);
}

#[test]
#[ignore = "compares a browser publication with the hostless driver"]
fn seeded_web_lines_match_the_hostless_driver() {
    check(BOTH, LINES, HTTPS, false, SUITE);
}

/// `exact test` opens no WebSocket source.
#[test]
#[ignore = "launches a browser"]
fn the_messages_of_a_socket_follow_the_same_rules() {
    check(&["exact test web"], SOCKET, WSS, false, SUITE);
    check(&["exact test web"], SOCKET, WSS, true, AGAIN);
}

#[test]
#[ignore = "launches a browser"]
fn a_browser_test_names_a_module_stream_that_it_cannot_replace() {
    let files: super::super::Files = &[
        ("app.json", br#"{"app":{"id":"example.test","name":"Test"},"packages":["local/meter"]}"#),
        ("app.contract", b"use samples from \"local/meter\"\nsource load() -> string:\n  url \"https://api.test/name\"\ncomponent App:\n  resource level = samples() as shape string else empty()\n  resource name = load() as shape string else empty()\n  view:\n    text (pending(level) ? name : \"on\") testId=\"level\"\n"),
        ("modules/meter/module.contract", b"module:\n  stream samples: string latest-value\n"),
        ("modules/meter/web/index.mjs", b"export async function* samples() { yield 'a'; }\n"),
        ("app.test.contract", b"test \"level\":\n  answer fetch \"https://api.test/name\" with 200 7\n  clock data\n  answer events \"level\" with [at 0 \"b\"]\n  expect text \"level\" == \"on\"\n"),
    ];
    let (out, _) = run("exact test web", files);
    let [misfit, found] = &out.findings[..] else {
        panic!("{:#?}", out.findings);
    };
    // The test stops here, but the answer that the app could not use is still named.
    assert_eq!(misfit.severity, exact_diag::Severity::Warning, "{misfit:?}");
    assert_eq!(misfit.range.as_ref().unwrap().line, 2, "{misfit:?}");
    assert_eq!(found.id, "verify.incomplete", "{found:?}");
    assert!(
        found
            .message
            .contains("runs the module that \"level\" reads"),
        "{found:?}"
    );
}

#[test]
#[ignore = "launches a browser"]
fn a_browser_test_does_not_count_the_calls_of_a_module_stream() {
    let suite = b"test \"none\":\n  expect sent samples times == 0\ntest \"one\":\n  expect sent samples times == 1\ntest \"argument\":\n  expect sent samples.0 == \"a\"\n";
    let files: super::super::Files = &[
        ("app.json", br#"{"app":{"id":"example.test","name":"Test"},"packages":["local/meter"]}"#),
        ("app.contract", b"use samples from \"local/meter\"\ncomponent App:\n  resource level = samples() as shape string else empty()\n  view:\n    text (pending(level) ? \"waiting\" : \"on\") testId=\"level\"\n"),
        ("modules/meter/module.contract", b"module:\n  stream samples: string latest-value\n"),
        ("modules/meter/web/index.mjs", b"export async function* samples() { yield 'a'; }\n"),
        ("app.test.contract", suite),
    ];
    let (out, _) = run("exact test web", files);
    let found = |f: &exact_diag::Diagnostic| (f.id.to_string(), f.range.as_ref().unwrap().line);
    let found: Vec<_> = out.findings.iter().map(found).collect();
    let unknown = |line| ("verify.incomplete".to_owned(), line);
    assert_eq!(found, [2, 4, 6].map(unknown), "{:#?}", out.findings);
    assert!(out.findings[0].message.contains("`samples`"));
}
