use super::*;
use crate::failure_tests::Host;
use crate::kept_tests::booted;

const APP: &str = r#"type Edit = { text: string }
source edits() -> Edit:
  url "http://127.0.0.1:9/edits"
component App:
  state live = true
  state log = ""
  state ends = 0
  state why = "none"
  resource event = edits() when live as shape Edit else empty()
  action record:
    log = log + event.text + "|"
    live = event.text != "stop"
  action opened:
    log = log + "open|"
  action closed:
    ends = ends + 1
    why = match failure(event) { case some(f) => f.code + " " + f.message, case none => "none" }
  action toggle:
    live = !live
  action again:
    refresh event
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      button "Again" press=again testId="again"
      text log
      text why
"#;

struct Stream {
    host: Host,
    id: u64,
    now: f64,
    media: &'static str,
}

impl Stream {
    fn new(reconnect: bool) -> Self {
        Self::of(APP, reconnect)
    }

    fn of(app: &str, reconnect: bool) -> Self {
        Self::reading(app, reconnect, false)
    }

    fn ndjson(reconnect: bool) -> Self {
        let source = "edits\"\n  header \"accept\" \"application/x-ndjson\"\n";
        Self::reading(&APP.replace("edits\"\n", source), reconnect, true)
    }

    fn reading(app: &str, reconnect: bool, ndjson: bool) -> Self {
        let mut host = booted(&contract::compile(app).unwrap());
        let [reconnect, lines] = [reconnect, ndjson].map(u8::from);
        let rows = format!("event record opened closed 60000 {reconnect} {lines}");
        host.engine.declare_event_streams(&rows);
        let mut stream = Self {
            host,
            id: 0,
            now: 0.,
            media: if ndjson {
                "application/x-ndjson"
            } else {
                "text/event-stream"
            },
        };
        stream.press("again");
        assert_eq!(stream.started(), Some(0));
        stream
    }

    fn press(&mut self, name: &str) {
        let node = self.host.node(name);
        assert_eq!(
            self.host.engine.post(Event::Press { node }),
            Verdict::Queued
        );
        assert_eq!(self.host.engine.run(), Verdict::Accepted);
    }

    /// What the host is told, after the carrier's own poll finds nothing to send.
    fn commands(&mut self) -> Vec<StreamCommand> {
        self.host.engine.take_cancelled();
        assert!(self.host.engine.take_work().is_empty());
        self.host.engine.take_stream_commands()
    }

    /// Follow the connection that the engine asks for, and return its wait.
    fn started(&mut self) -> Option<u32> {
        self.commands()
            .into_iter()
            .rev()
            .find_map(|command| match command {
                StreamCommand::Start {
                    id,
                    wait_ms,
                    headers,
                    ..
                } => {
                    let accept =
                        (headers.iter()).filter(|(name, _)| name.eq_ignore_ascii_case("accept"));
                    assert_eq!(
                        accept.map(|(_, value)| value).collect::<Vec<_>>(),
                        [self.media]
                    );
                    self.id = id;
                    Some(wait_ms)
                }
                _ => None,
            })
    }

    fn input(&mut self, input: StreamInput<'_>) {
        self.host.engine.stream_input(self.id, input, self.now);
    }

    fn open(&mut self) {
        let media = format!("{}; charset=utf-8", self.media.to_uppercase());
        self.input(StreamInput::Open(200, &media));
    }

    fn slot(&self, name: &str) -> Value {
        let engine = &self.host.engine;
        let at = (engine.plan.slots.iter())
            .position(|s| engine.plan.str(s.name) == name)
            .expect("declared state");
        let session = engine.session.as_ref().expect("open session");
        (session
            .slot(exact_plan::SlotsId(at as u32))
            .expect("a value"))
        .clone()
    }

    fn holds(&self, log: &str, ends: f64, why: &str) {
        assert_eq!(self.slot("log"), Value::str(log));
        assert_eq!(self.slot("ends"), Value::Number(ends));
        assert_eq!(self.slot("why"), Value::str(why));
    }
}

const TWO: &str = "\u{feff}: hi\r\nid: 7\r\ndata: {\"text\":\r\ndata: \"é1\"}\r\n\r\ndata:{\"text\":\"two\"}\r\n\r\n";

#[test]
fn two_events_in_one_read_are_two_turns_and_any_cut_gives_the_same() {
    for bytes in [
        TWO.to_owned(),
        TWO.replace("\r\n", "\n"),
        TWO.replace("\r\n", "\r"),
    ] {
        let bytes = bytes.as_bytes();
        for cut in 0..=bytes.len() {
            let mut stream = Stream::new(false);
            stream.open();
            let turns = stream.host.engine.next_turn_index();
            stream.input(StreamInput::Bytes(&bytes[..cut]));
            stream.input(StreamInput::Bytes(&bytes[cut..]));
            stream.holds("open|é1|two|", 0., "none");
            assert_eq!(stream.host.engine.next_turn_index(), turns + 2);
        }
    }
    let mut lossy = Stream::new(false);
    lossy.open();
    // The seeded reader drops what follows the first event of a read.
    let mut decoder = Decoder::default();
    let (_, rest) = decoder.next(TWO.as_bytes()).unwrap().unwrap();
    lossy.input(StreamInput::Bytes(
        &TWO.as_bytes()[..TWO.len() - rest.len()],
    ));
    assert_ne!(lossy.slot("log"), Value::str("open|é1|two|"));
}

const LINES: &str = "\u{feff}{\"text\":\"é1\"}\r\n\r\n{\"text\":\r\"two\"}\n \n{\"text\":\"3\"}\n";

#[test]
fn each_line_of_ndjson_is_a_turn_and_any_cut_gives_the_same() {
    let bytes = LINES.as_bytes();
    for cut in 0..=bytes.len() {
        let mut stream = Stream::ndjson(false);
        stream.open();
        let turns = stream.host.engine.next_turn_index();
        stream.input(StreamInput::Bytes(&bytes[..cut]));
        stream.input(StreamInput::Bytes(&bytes[cut..]));
        assert_eq!(stream.host.engine.next_turn_index(), turns + 3);
        stream.input(StreamInput::Closed);
        stream.holds("open|é1|two|3|", 1., "none");
    }
}

#[test]
fn ndjson_refuses_what_is_no_line_and_the_next_connection_starts_a_new_one() {
    let long = format!("{{\"text\":\"{}\"}}\n", "x".repeat(65_536));
    for (input, why) in [
        (
            StreamInput::Bytes(b"data: {\"text\":\"a\"}\n"),
            "error Invalid stream event",
        ),
        (
            StreamInput::Bytes(long.as_bytes()),
            "error Event exceeds 64 KiB",
        ),
        (
            StreamInput::Open(200, "text/event-stream"),
            "error Expected HTTP 200 application/x-ndjson",
        ),
    ] {
        let mut stream = Stream::ndjson(true);
        stream.open();
        stream.input(input);
        stream.holds("open|", 1., why);
    }
    // A cut line is a value that the app would otherwise miss without a word.
    for reconnect in [false, true] {
        let mut stream = Stream::ndjson(reconnect);
        stream.open();
        stream.input(StreamInput::Bytes(b"{\"text\":\"a\"}\n{\"text\":\"b"));
        stream.input(StreamInput::Closed);
        if !reconnect {
            stream.holds("open|a|", 1., "error The last line is not complete");
            continue;
        }
        assert_eq!(stream.started(), Some(1000));
        stream.open();
        stream.input(StreamInput::Bytes(b"{\"text\":\"b\"}\n"));
        stream.holds("open|a|open|b|", 0., "none");
    }
}

#[test]
fn a_callback_that_closes_the_gate_drops_the_rest_of_the_read() {
    let mut stream = Stream::new(false);
    stream.open();
    let id = stream.id;
    stream.input(StreamInput::Bytes(
        b"data: {\"text\":\"stop\"}\n\ndata: {\"text\":\"late\"}\n\n",
    ));
    stream.input(StreamInput::Closed);
    stream.holds("open|stop|", 0., "none");
    assert_eq!(stream.commands(), [StreamCommand::Stop(id)]);
    stream.press("toggle");
    assert_eq!(stream.started(), Some(0));
    assert_ne!(stream.id, id);
}

#[test]
fn an_end_runs_once_with_its_reason_and_nothing_opens_by_itself() {
    let event = "data: {\"text\":\"a\"}\n\n";
    let long = format!("data: {{\"text\":\"a\"}}\n:{}\n\n", "x".repeat(65_536));
    for (input, log, why) in [
        (StreamInput::Idle, "open|", "timeout Stream idle"),
        (StreamInput::Closed, "open|", "none"),
        (StreamInput::Failed("lost"), "open|", "error lost"),
        (
            StreamInput::Bytes(b"data: 7\n\n"),
            "open|",
            "error Invalid stream event",
        ),
        (
            StreamInput::Bytes(b"data: \xff\n"),
            "open|",
            "error Event is not UTF-8",
        ),
        (
            StreamInput::Bytes(long.as_bytes()),
            "open|",
            "error Event exceeds 64 KiB",
        ),
        (
            StreamInput::Open(302, "text/event-stream"),
            "open|",
            "error Expected HTTP 200 text/event-stream",
        ),
    ] {
        let mut stream = Stream::new(false);
        stream.open();
        stream.input(input);
        stream.input(StreamInput::Idle);
        stream.input(StreamInput::Bytes(event.as_bytes()));
        stream.holds(log, 1., why);
        assert_eq!(stream.started(), None);
        stream.press("again");
        assert_eq!(stream.started(), Some(0));
    }
}

#[test]
fn a_dropped_connection_opens_again_after_a_growing_wait() {
    let mut stream = Stream::new(true);
    for wait in [1000, 2000, 4000, 8000, 16_000, 30_000, 30_000] {
        stream.input(StreamInput::Failed("refused"));
        assert_eq!(stream.started(), Some(wait));
    }
    stream.input(StreamInput::Open(503, ""));
    assert_eq!(stream.started(), Some(30_000));
    // An event, or a connection that lasted, starts the count again.
    stream.open();
    stream.input(StreamInput::Bytes(b"data: {\"text\":\"a\"}\n\ndata: {\"te"));
    stream.input(StreamInput::Closed);
    assert_eq!(stream.started(), Some(1000));
    stream.open();
    stream.now += 29_999.;
    stream.input(StreamInput::Closed);
    assert_eq!(stream.started(), Some(2000));
    stream.open();
    stream.now += 30_000.;
    stream.input(StreamInput::Idle);
    assert_eq!(stream.started(), Some(1000));
    stream.holds("open|a|open|open|", 0., "none");
    // The next connection cannot repair an answer that is no stream.
    let waiting = stream.id;
    stream.input(StreamInput::Open(404, "text/plain"));
    stream.holds(
        "open|a|open|open|",
        1.,
        "error Expected HTTP 200 text/event-stream",
    );
    assert_eq!(stream.commands(), [StreamCommand::Stop(waiting)]);
}

#[test]
fn a_closed_gate_or_a_refresh_cancels_the_wait() {
    for action in ["toggle", "again"] {
        let mut stream = Stream::new(true);
        stream.input(StreamInput::Closed);
        assert_eq!(stream.started(), Some(1000));
        let waiting = stream.id;
        stream.press(action);
        let commands = stream.commands();
        assert!(
            commands.contains(&StreamCommand::Stop(waiting)),
            "{commands:?}"
        );
        assert_eq!(commands.len(), if action == "again" { 2 } else { 1 });
        stream.holds("", 0., "none");
    }
}

#[test]
fn a_changed_argument_opens_a_new_connection_even_when_the_request_reads_the_same() {
    // Nothing in the request names the token.
    let app = (APP.replace("edits() -> Edit", "edits(id: string, token: number) -> Edit"))
        .replace("/edits\"", "/edits/{id}\"")
        .replace("edits() when", "edits(id) with token when")
        .replace("state live", "state id = \"a\"\n  state token = 1\n  state live")
        .replace(
            "  action again:",
            "  action renew:\n    token = token + 1\n  action move:\n    id = \"b\"\n  action peek:\n    why = event.text\n  action again:",
        )
        .replace(
            "      text log",
            "      button \"Renew\" press=renew testId=\"renew\"\n      button \"Move\" press=move testId=\"move\"\n      button \"Peek\" press=peek testId=\"peek\"\n      text log",
        );
    let mut stream = Stream::of(&app, false);
    // `with` says who asks, so the last event stays. Another subject clears it.
    for (action, text) in [("renew", "one"), ("renew", "one"), ("move", "")] {
        stream.open();
        stream.input(StreamInput::Bytes(b"data: {\"text\":\"one\"}\n\n"));
        let old = stream.id;
        assert_eq!(stream.commands(), [StreamCommand::Read(old)]);
        stream.press(action);
        let commands = stream.commands();
        let [StreamCommand::Stop(stopped), StreamCommand::Start { id, wait_ms: 0, .. }] =
            commands[..]
        else {
            panic!("{action}: {commands:?}");
        };
        assert_eq!(stopped, old);
        stream.press("peek");
        assert_eq!(stream.slot("why"), Value::str(text), "{action}");
        // The old connection says nothing more, and the app sees no end.
        stream.input(StreamInput::Bytes(b"data: {\"text\":\"late\"}\n\n"));
        assert_eq!(stream.slot("ends"), Value::Number(0.));
        stream.id = id;
    }
}
