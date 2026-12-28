use super::*;
use std::io::{BufRead, BufReader, Write};
use std::net::{TcpListener, TcpStream};

pub(super) const WAIT: Duration = Duration::from_secs(10);

const APP: &str = r#"type Edit = { text: string }
source edits(room: string, token: string) -> Edit:
  url "http://ADDRESS/{room}"
  header "X-Token" "{token}"
component App:
  state live = true
  state log = ""
  resource event = edits("general", "secret") when live as shape Edit else empty()
  action opened:
    log = log + "open|"
  action record:
    log = log + event.text + "|"
  action closed:
    log = log + "end|"
  action toggle:
    live = !live
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      text log testId="log"
      text (pending(event) ? "waiting" : "current") testId="pending"
      text match failure(event) { case some(f) => f.code, case none => "none" } testId="why"
"#;

pub(super) struct Page<C: Calls = ()> {
    pub host: Host<C>,
    pub server: TcpListener,
    woken: mpsc::Receiver<()>,
}

/// What the client asked, and its connection.
struct Asked {
    lines: Vec<String>,
    stream: TcpStream,
}

impl Asked {
    fn open(&mut self) {
        self.send("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n\r\n");
    }

    fn send(&mut self, text: &str) {
        self.stream.write_all(text.as_bytes()).unwrap();
    }

    fn wait_for_close(&mut self) {
        // A socket that a shutdown cut off can read as reset.
        let end = self.stream.read(&mut [0]);
        let reset = |e: std::io::Error| e.kind() == std::io::ErrorKind::ConnectionReset;
        assert!(end.map_or_else(reset, |n| n == 0));
    }
}

impl Page {
    fn open(idle_ms: u32, reconnect: bool) -> Self {
        Self::of(APP, idle_ms, reconnect, "0")
    }

    /// `format` is the last word of a row.
    pub fn of(app: &str, idle_ms: u32, reconnect: bool, format: &str) -> Self {
        Self::calling(app, idle_ms, reconnect, format, |_| ())
    }
}

impl<C: Calls> Page<C> {
    fn calling(
        app: &str,
        idle_ms: u32,
        reconnect: bool,
        format: &str,
        calls: impl FnOnce(&exact_plan::Plan) -> C,
    ) -> Self {
        let server = TcpListener::bind(("127.0.0.1", 0)).unwrap();
        let address = server.local_addr().unwrap().to_string();
        let plan = contract::compile(&app.replace("ADDRESS", &address)).unwrap();
        let platform = crate::font::platform(&plan).unwrap();
        let links = exact_core_link::dynamic_window(exact_core_plan::StyleColumn::Neutral, true);
        let calls = calls(&plan);
        let start = (1, "/", |_: &mut exact_core_engine::CoreEngine| {});
        let mut host = Host::start_measured(plan, start, calls, (), (256, 144), links, platform)
            .unwrap_or_else(|e| panic!("{e}"));
        let reconnect = u8::from(reconnect);
        host.read_streams(Declared {
            rows: format!("event record opened closed {idle_ms} {reconnect} {format}"),
            interrupt: |_| {},
        });
        let (wake, woken) = mpsc::channel();
        host.wake_with(Box::new(move || {
            let _ = wake.send(());
        }));
        host.settle().unwrap();
        host.frame().unwrap();
        Self {
            host,
            server,
            woken,
        }
    }

    fn accept(&self) -> Asked {
        let (stream, _) = self.server.accept().unwrap();
        stream.set_read_timeout(Some(WAIT)).unwrap();
        let lines = BufReader::new(&stream).lines().map(Result::unwrap);
        let lines = lines.take_while(|line| !line.is_empty()).collect();
        Asked { lines, stream }
    }

    pub fn toggle(&mut self) {
        self.press("toggle");
    }

    pub fn press(&mut self, name: &str) {
        self.host.set_focus(self.host.find(name));
        self.host.frame().unwrap();
        self.host
            .stroke("Enter", Default::default(), false)
            .unwrap();
        self.host.frame().unwrap();
    }

    pub fn until(&mut self, name: &str, shown: &str) {
        let deadline = Instant::now() + WAIT;
        while self.host.text(name).as_deref() != Some(shown) {
            let left = deadline.saturating_duration_since(Instant::now());
            let woken = self.woken.recv_timeout(left);
            woken.unwrap_or_else(|_| panic!("{name}: {:?}", self.host.text(name)));
            self.host.settle().unwrap();
            self.host.frame().unwrap();
        }
    }
}

#[test]
fn each_event_runs_in_order_and_a_closed_gate_closes_the_socket() {
    let mut page = Page::open(60_000, true);
    let mut asked = page.accept();
    assert_eq!(asked.lines[0], "GET /general HTTP/1.1");
    let sent = |line: &str| asked.lines.iter().any(|l| l.eq_ignore_ascii_case(line));
    assert!(sent("accept: text/event-stream") && sent("x-token: secret"));
    asked.open();
    page.until("log", "open|");
    // Half an event shows nothing. The rest of it comes with two more, in one packet.
    asked.send("data: {\"text\":\"on");
    asked.send("e\"}\n\ndata: {\"text\":\"two\"}\n\ndata: {\"text\":\"three\"}\n\n");
    page.until("log", "open|one|two|three|");
    assert_eq!(page.host.text("pending").unwrap(), "current");
    // An event that no single piece holds.
    let long = "x".repeat(3 * PIECE);
    asked.send(&format!("data: {{\"text\":\"{long}\"}}\n\n"));
    page.until("log", &format!("open|one|two|three|{long}|"));
    page.toggle();
    asked.wait_for_close();
    let _ = asked.stream.write_all(b"data: {\"text\":\"late\"}\n\n");
    page.host.settle().unwrap();
    page.until("log", &format!("open|one|two|three|{long}|"));
    // The next connection has a new number, and nothing of the last one.
    page.toggle();
    let mut asked = page.accept();
    asked.open();
    page.until("log", &format!("open|one|two|three|{long}|open|"));
    drop(page);
    asked.wait_for_close();
}

/// An action hands each event to app.ts, and the answers keep their order.
#[cfg(feature = "script-worker")]
#[test]
fn a_script_receives_each_event_until_its_window_closes() {
    let app = APP.replace(
        "component App:",
        "component App:\n  mutation told as shape string",
    );
    let app = app.replace(
        "    log = log + event.text + \"|\"\n",
        "    send told = loud(told ?? \"\", event.text)\n",
    );
    let app = app.replace(
        "      text log testId=\"log\"\n",
        "      text log testId=\"log\"\n      text (told ?? \"none\") testId=\"told\"\n",
    );
    let script = "export const loud = (heard: string, text: string): string =>
  heard + text.toUpperCase() + \"|\";";
    let mut page = Page::calling(&app, 60_000, true, "0", |plan| {
        let module = exact_js_ibex_compile::compile_module("app.ts", script)
            .unwrap()
            .bytes;
        crate::worker::Worker::verified(plan, module, &[]).unwrap()
    });
    let mut asked = page.accept();
    asked.open();
    asked.send("data: {\"text\":\"one\"}\n\n");
    page.until("told", "ONE|");
    asked.send("data: {\"text\":\"two\"}\n\n");
    page.until("told", "ONE|TWO|");
    drop(page);
    asked.wait_for_close();
}

#[test]
fn each_line_of_an_ndjson_answer_is_an_event() {
    let accept = "  header \"Accept\" \"application/x-ndjson\"\ncomponent App:";
    let app = APP.replace("component App:", accept);
    let mut page = Page::of(&app, 60_000, false, "1");
    let mut asked = page.accept();
    let accepts: Vec<_> = asked.lines.iter().map(|l| l.to_ascii_lowercase()).collect();
    let mut accepts = accepts.iter().filter(|l| l.starts_with("accept:"));
    assert_eq!(accepts.next().unwrap(), "accept: application/x-ndjson");
    assert_eq!(accepts.next(), None);
    asked.send("HTTP/1.1 200 OK\r\nContent-Type: application/x-ndjson\r\n\r\n");
    asked.send("{\"text\":\"one\"}\n{\"text\":\"two\"}\n{\"te");
    page.until("log", "open|one|two|");
    // The connection cuts the third line.
    drop(asked);
    page.until("log", "open|one|two|end|");
    assert_eq!(page.host.text("why").unwrap(), "error");
}

#[test]
fn a_silent_or_refused_stream_ends_once() {
    let mut page = Page::open(1000, false);
    let mut asked = page.accept();
    asked.open();
    // The bytes of a comment start the limit again.
    for _ in 0..6 {
        std::thread::sleep(Duration::from_millis(200));
        asked.send(": still here\n");
    }
    page.until("log", "open|end|");
    asked.wait_for_close();
    assert_eq!(page.host.text("why").unwrap(), "timeout");
    page.toggle();
    page.toggle();
    let mut asked = page.accept();
    asked.send("HTTP/1.1 302 Found\r\nLocation: /other\r\nContent-Length: 0\r\n\r\n");
    page.until("log", "open|end|end|");
    asked.wait_for_close();
    assert_eq!(page.host.text("why").unwrap(), "error");
}

#[test]
fn a_dropped_stream_opens_again_after_a_second() {
    let mut page = Page::open(60_000, true);
    let mut asked = page.accept();
    asked.open();
    asked.send("data: {\"text\":\"one\"}\n\n");
    page.until("log", "open|one|");
    let dropped = Instant::now();
    drop(asked);
    page.until("pending", "waiting");
    let mut asked = page.accept();
    assert!(dropped.elapsed() >= Duration::from_secs(1));
    asked.open();
    page.until("log", "open|one|open|");
    // A gate that closes during the wait cancels it.
    drop(asked);
    page.host.settle().unwrap();
    asked = {
        page.toggle();
        page.toggle();
        page.accept()
    };
    asked.open();
    page.until("log", "open|one|open|open|");
}

#[test]
fn a_reader_takes_the_next_piece_only_when_asked() {
    let server = TcpListener::bind(("127.0.0.1", 0)).unwrap();
    let url = format!("http://{}/", server.local_addr().unwrap());
    let answer = std::thread::spawn(move || {
        let mut stream = server.accept().unwrap().0;
        let _ = stream.read(&mut [0; PIECE]);
        let body = "x".repeat(3 * PIECE);
        let _ = write!(stream, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n{body}");
    });
    let mailbox = Arc::new(Mailbox::default());
    // Nobody is left to ask.
    let asked = mpsc::channel().1;
    let reader = Reader {
        id: 1,
        url,
        headers: Vec::new(),
        agent: crate::http_agent::streaming(WAIT),
        asked,
        mailbox: Arc::downgrade(&mailbox),
    };
    assert!(reader.read().is_none());
    answer.join().unwrap();
}
