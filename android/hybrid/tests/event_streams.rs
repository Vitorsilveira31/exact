//! The commands and inputs of a declared stream (LLP 1016.000 D12). One library reads the rows of
//! every app, as a host in an installed toolchain does.
#![cfg(exact_event_streams)]

use exact_android::{streams::Heard, window::AndroidApp, BootInputs, FixedMeasure, Session};
use exact_core_engine::StreamInput;
use exact_engine_api::{SafeAreaInsets, Viewport};
use wire::Mirror;

mod wire;

const EVENTS: &str = "event record opened closed 1000 1 0";
const LINES: &str = "line record opened closed 1000 1 1";

const CONTRACT: &str = r#"
source edits(room: string) -> string:
  url "https://127.0.0.1:4433/{room}"
component App:
  state room = "one"
  state live = true
  state log = ""
  resource event = edits(room) when live as shape string else empty()
  action record:
    log = log + event + "|"
    live = event != "stop"
  action opened:
    log = log + "open|"
  action closed:
    log = log + "end|"
  action move:
    room = "two"
  view:
    column:
      text `${event} ${log}`
      button "Move" press=move testId="move"
"#;

/// A kind, a connection and what follows them.
#[derive(Debug, PartialEq)]
enum Command {
    Start(u64, u32, u32, String),
    Read(u64),
    Stop(u64),
    Send(u64, String),
}

fn commands(session: &mut Session, now: u64) -> Vec<Command> {
    let frame = session.take_streams(now);
    let mut rest = &frame[..];
    let mut take = |count: usize| {
        let (head, tail) = rest.split_at(count);
        rest = tail;
        head
    };
    let mut found = Vec::new();
    let mut left = frame.len();
    while left > 0 {
        let kind = take(1)[0];
        let id = u64::from_le_bytes(take(8).try_into().unwrap());
        left -= 9;
        found.push(match kind {
            0 => {
                let [idle, wait, count] =
                    [(); 3].map(|_| u32::from_le_bytes(take(4).try_into().unwrap()));
                left -= 12 + count as usize;
                let request = String::from_utf8(take(count as usize).to_vec()).unwrap();
                Command::Start(id, idle, wait, request)
            }
            1 => Command::Read(id),
            2 => Command::Stop(id),
            _ => {
                let count = u32::from_le_bytes(take(4).try_into().unwrap());
                left -= 4 + count as usize;
                Command::Send(
                    id,
                    String::from_utf8(take(count as usize).to_vec()).unwrap(),
                )
            }
        });
    }
    found
}

struct App {
    session: Session,
    mirror: Mirror,
}

impl App {
    fn new() -> Self {
        Self::with(CONTRACT, EVENTS)
    }

    fn with(source: &str, event_streams: &str) -> Self {
        let plan = contract::compile(source).unwrap();
        let viewport = Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        };
        let session = Session::boot_with_inputs(
            &plan.encode(),
            1,
            viewport,
            SafeAreaInsets::default(),
            FixedMeasure,
            BootInputs {
                event_streams,
                ..Default::default()
            },
        );
        Self {
            session: session.unwrap(),
            mirror: Mirror::default(),
        }
    }

    fn press(&mut self, id: &str) {
        let node = self.mirror.by_test_id(id).unwrap();
        let generation = self.mirror.nodes[&node].generation;
        let revision = self.mirror.revision;
        assert!(self.session.press(revision, node, generation, 1));
    }

    fn shown(&mut self) -> String {
        if let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.mirror.apply(&delta);
        }
        self.mirror.texts_under(self.mirror.roots[0])[0].clone()
    }
}

/// Gives one input as `EventStreams.kt` does.
fn hear(app: &mut App, id: u64, kind: i32, status: u16, text: &str) {
    let heard = Heard {
        id,
        kind,
        status,
        data: text.into(),
    };
    app.session.hear_stream(heard, 1);
}

fn start(id: u64, wait: u32, room: &str) -> Command {
    let request = format!("https://127.0.0.1:4433/{room}\0Accept\0text/event-stream");
    Command::Start(id, 1000, wait, request)
}

#[test]
fn a_stream_opens_once_and_each_event_is_a_turn() {
    let mut app = App::new();
    assert!(
        app.session.take_http_requests().is_empty(),
        "the carrier of single answers sends it too"
    );
    assert_eq!(commands(&mut app.session, 0), [start(1, 0, "one")]);
    assert_eq!(app.shown(), " ");
    let open = StreamInput::Open(200, "text/event-stream; charset=utf-8");
    app.session.stream_input(1, open, 10);
    assert_eq!(commands(&mut app.session, 10), []);
    let two = b"data: \"a\"\n\ndata: \"b\"\n\ndata: \"c";
    app.session.stream_input(1, StreamInput::Bytes(two), 20);
    assert_eq!(commands(&mut app.session, 20), [Command::Read(1)]);
    assert_eq!(app.shown(), "b open|a|b|");
    let rest = b"\"\n\ndata: \"stop\"\n\ndata: \"late\"\n\n";
    app.session.stream_input(1, StreamInput::Bytes(rest), 30);
    assert_eq!(commands(&mut app.session, 30), [Command::Stop(1)]);
    assert_eq!(app.shown(), " open|a|b|c|stop|");
}

#[test]
fn a_silent_connection_opens_again_and_a_refused_one_ends() {
    let mut app = App::new();
    commands(&mut app.session, 0);
    for (id, wait) in [(1, 1000), (2, 2000), (3, 4000)] {
        app.session.stream_input(id, StreamInput::Idle, 0);
        let again = [Command::Stop(id), start(id + 1, wait, "one")];
        assert_eq!(commands(&mut app.session, 0), again);
    }
    let refused = StreamInput::Open(302, "");
    app.session.stream_input(4, refused, 0);
    assert_eq!(commands(&mut app.session, 0), [Command::Stop(4)]);
    assert_eq!(app.shown(), " end|");
}

#[test]
fn a_changed_argument_replaces_the_connection_and_its_event() {
    let mut app = App::new();
    commands(&mut app.session, 0);
    let open = StreamInput::Open(200, "text/event-stream");
    app.session.stream_input(1, open, 0);
    let event = StreamInput::Bytes(b"data: \"a\"\n\n");
    app.session.stream_input(1, event, 0);
    commands(&mut app.session, 0);
    assert_eq!(app.shown(), "a open|a|");
    app.press("move");
    let moved = [Command::Stop(1), start(2, 0, "two")];
    assert_eq!(commands(&mut app.session, 1), moved);
    let late = StreamInput::Bytes(b"data: \"late\"\n\n");
    app.session.stream_input(1, late, 2);
    assert_eq!(app.shown(), " open|a|");
}

#[test]
fn each_line_of_an_ndjson_source_is_a_turn() {
    let header = "\"https://127.0.0.1:4433/{room}\"\n  header \"Accept\" \"application/x-ndjson\"";
    let lines = CONTRACT
        .replace("\"https://127.0.0.1:4433/{room}\"", header)
        .replace("event", "line");
    let mut app = App::with(&lines, LINES);
    let opened = commands(&mut app.session, 0);
    let request = "https://127.0.0.1:4433/one\0Accept\0application/x-ndjson".to_owned();
    assert_eq!(opened, [Command::Start(1, 1000, 0, request)]);
    let open = StreamInput::Open(200, "application/x-ndjson");
    app.session.stream_input(1, open, 0);
    let two = StreamInput::Bytes(b"\"a\"\n\"b\"\n");
    app.session.stream_input(1, two, 0);
    assert_eq!(app.shown(), "b open|a|b|");
}

#[test]
fn a_window_reads_the_rows_that_its_app_was_given() {
    let plan = contract::compile(CONTRACT).unwrap().encode();
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let window = |rows: &str| {
        let app = AndroidApp::from_bytes(&plan).unwrap();
        app.event_streams.set(rows.into()).unwrap();
        let insets = SafeAreaInsets::default();
        let session = Session::new_in_app(
            &app,
            1,
            true,
            false,
            "/",
            None,
            viewport,
            insets,
            FixedMeasure,
            || {},
        );
        session.unwrap()
    };
    let mut streams = window(EVENTS);
    assert!(streams.take_http_requests().is_empty());
    assert_eq!(commands(&mut streams, 0), [start(1, 0, "one")]);
    let mut other = window(LINES);
    assert_eq!(commands(&mut other, 0), []);
    assert!(!other.take_http_requests().is_empty());
}

/// Two accounts share one app. The host answers its account calls as `Account.kt` does.
#[cfg(exact_local_calls)]
mod account {
    use super::*;
    use exact_plan::Value;

    const FEED: &str = r#"
type Account = { subject: string, state: string }
type Outcome = { ok: bool, code: string }
source edits(reader: string) -> string:
  url "https://127.0.0.1:4433/{reader}"
component App:
  resource account = exactAccount() as shape Account
  resource event = edits(account.subject) when account.state == "signed-in" as shape string else empty()
  mutation attempt as shape Outcome
  state log = ""
  action record:
    log = log + `${account.subject} got ${event}|`
  action closed:
    log = log + "end|"
  action login:
    send attempt = exactSignIn()
  action logout:
    send attempt = exactSignOut()
  view:
    column:
      text `${event} ${log}`
      button "Sign in" press=login testId="login"
      button "Sign out" press=logout testId="logout"
"#;

    /// Answers the one call that waits. Its record has these fields and no others.
    fn answer(app: &mut App, operation: &str, values: [Value; 2]) {
        let none = Value::list(vec![]);
        let calls = app.session.take_local_calls();
        let (ticket, _) = wire::local_call(&calls, "exact/account", operation, none);
        let reply = Value::record(values.into()).to_bytes();
        assert!(app.session.complete_local_call(ticket, Some(reply), 1));
    }

    /// The calls of a frame: a length, a ticket and the rest of each.
    fn tickets(mut frame: &[u8]) -> Vec<u64> {
        let mut found = Vec::new();
        while let Some((size, rest)) = frame.split_first_chunk() {
            let (call, rest) = rest.split_at(u32::from_le_bytes(*size) as usize);
            found.push(u64::from_le_bytes(call[..8].try_into().unwrap()));
            frame = rest;
        }
        found
    }

    fn account(app: &mut App, subject: &str) {
        let state = if subject.is_empty() {
            "signed-out"
        } else {
            "signed-in"
        };
        answer(app, "exactAccount", [subject.into(), state.into()]);
    }

    fn changes(app: &mut App, press: &str, operation: &str) {
        app.shown();
        app.press(press);
        answer(app, operation, [Value::Bool(true), "ok".into()]);
    }

    /// An app whose first reader has an open stream with one event.
    fn signed_in() -> App {
        let mut app = App::with(FEED, EVENTS);
        assert_eq!(commands(&mut app.session, 0), []);
        account(&mut app, "");
        assert_eq!(commands(&mut app.session, 0), []);
        changes(&mut app, "login", "exactSignIn");
        assert_eq!(commands(&mut app.session, 0), []);
        account(&mut app, "ann");
        assert_eq!(commands(&mut app.session, 0), [start(1, 0, "ann")]);
        hear(&mut app, 1, 0, 200, "text/event-stream");
        hear(&mut app, 1, 1, 0, "data: \"a\"\n\n");
        assert_eq!(commands(&mut app.session, 0), [Command::Read(1)]);
        assert_eq!(app.shown(), "a ann got a|");
        app
    }

    #[test]
    fn a_new_account_gets_nothing_from_the_stream_of_the_one_before() {
        let mut app = signed_in();
        changes(&mut app, "login", "exactSignIn");
        hear(&mut app, 1, 1, 0, "data: \"late\"\n\n");
        assert_eq!(commands(&mut app.session, 1), []);
        account(&mut app, "bob");
        let replaced = [Command::Stop(1), start(2, 0, "bob")];
        assert_eq!(commands(&mut app.session, 1), replaced);
        hear(&mut app, 1, 1, 0, "data: \"later\"\n\n");
        assert_eq!(app.shown(), " ann got a|");
        hear(&mut app, 2, 0, 200, "text/event-stream");
        hear(&mut app, 2, 1, 0, "data: \"b\"\n\n");
        assert_eq!(app.shown(), "b ann got a|bob got b|");
    }

    #[test]
    fn a_sign_out_stops_the_stream_and_drops_what_came_late() {
        let mut app = signed_in();
        changes(&mut app, "logout", "exactSignOut");
        hear(&mut app, 1, 1, 0, "data: \"late\"\n\n");
        account(&mut app, "");
        assert_eq!(commands(&mut app.session, 1), [Command::Stop(1)]);
        hear(&mut app, 1, 1, 0, "data: \"later\"\n\n");
        assert_eq!(app.shown(), " ann got a|");
    }

    #[test]
    fn a_late_record_waits_for_every_read_of_the_account() {
        let read = "  resource account = exactAccount() as shape Account\n";
        let second = read.replace("account =", "again =");
        let mut app = App::with(&FEED.replace(read, &format!("{read}{second}")), EVENTS);
        let person = |app: &mut App, ticket, subject: &str| {
            let reply = Value::record(vec![subject.into(), "signed-in".into()]);
            let reply = Some(reply.to_bytes());
            assert!(app.session.complete_local_call(ticket, reply, 1));
        };
        for ticket in tickets(&app.session.take_local_calls()) {
            person(&mut app, ticket, "ann");
        }
        assert_eq!(commands(&mut app.session, 0), [start(1, 0, "ann")]);
        hear(&mut app, 1, 0, 200, "text/event-stream");
        changes(&mut app, "login", "exactSignIn");
        let [first, last] = tickets(&app.session.take_local_calls())[..] else {
            panic!("each resource reads the account");
        };
        person(&mut app, last, "bob");
        hear(&mut app, 1, 1, 0, "data: \"late\"\n\n");
        assert_eq!(app.shown(), " ");
        person(&mut app, first, "bob");
        let replaced = [Command::Stop(1), start(2, 0, "bob")];
        assert_eq!(commands(&mut app.session, 1), replaced);
        assert_eq!(app.shown(), " ");
    }

    #[test]
    fn the_same_account_keeps_its_stream_and_what_it_brought() {
        let mut app = signed_in();
        changes(&mut app, "login", "exactSignIn");
        hear(&mut app, 1, 1, 0, "data: \"b\"\n\n");
        hear(&mut app, 1, 1, 0, "data: \"c\"\n\n");
        assert_eq!(app.shown(), "a ann got a|");
        account(&mut app, "ann");
        let read = [Command::Read(1), Command::Read(1)];
        assert_eq!(commands(&mut app.session, 1), read);
        assert_eq!(app.shown(), "c ann got a|ann got b|ann got c|");
    }
}

#[cfg(exact_socket_streams)]
#[test]
fn a_socket_echoes_what_the_app_sends_until_its_gate_closes() {
    let source = r#"
source room() -> string:
  url "wss://127.0.0.1:4433/room"
source say(text: string) -> bool:
  socket room
  body json
component App:
  state live = true
  state log = ""
  resource event = room() when live as shape string else empty()
  mutation said as shape bool queue
  action opened:
    log = log + "open|"
    send said = say("hello")
  action record:
    log = log + event + "|"
  action closed:
    log = log + "end|"
  action leave:
    live = false
  view:
    column:
      text `${log}${match said { case some(ok) => "said", case none => "" }}`
      button "Leave" press=leave testId="leave"
"#;
    let mut app = App::with(source, "event record opened closed 1000 1 socket");
    let request = "wss://127.0.0.1:4433/room".to_owned();
    let opened = [Command::Start(1, 1000, 0, request)];
    assert_eq!(commands(&mut app.session, 0), opened);
    hear(&mut app, 1, 0, 101, "");
    let sent = [Command::Send(1, r#"{"text":"hello"}"#.into())];
    assert_eq!(commands(&mut app.session, 1), sent);
    hear(&mut app, 1, 6, 1, "");
    hear(&mut app, 1, 5, 0, "\"hello\"");
    assert_eq!(commands(&mut app.session, 1), [Command::Read(1)]);
    assert_eq!(app.shown(), "open|hello|said");
    app.press("leave");
    assert_eq!(commands(&mut app.session, 1), [Command::Stop(1)]);
    hear(&mut app, 1, 5, 0, "\"late\"");
    assert_eq!(app.shown(), "open|hello|said");

    let mut app = App::with(source, "event record opened closed 1000 1 socket");
    commands(&mut app.session, 0);
    hear(&mut app, 1, 7, 0, "Binary WebSocket message");
    assert_eq!(commands(&mut app.session, 1), [Command::Stop(1)]);
    assert_eq!(app.shown(), "end|");
}
