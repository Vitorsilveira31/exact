//! The WebSockets of a worker's actor. The test is the host and the server.
use super::*;
use std::sync::{Condvar, Mutex};
use std::time::Duration;

const LIMIT: Duration = Duration::from_secs(10);

/// The actor echoes each message, and `count` returns how many events it heard.
const APP: &str = r#"
let events = 0, retained;
const ask = (name, ...args) => __exact_turn_host("@actor." + name, ...args);
const run = (id, data, kind) => {
  events++;
  if (kind !== "close") ask("send", id, kind + " " + data);
};
export function count(input) {
  if (input === "fill") retained = new ArrayBuffer(62 * 1024 * 1024);
  if (input === "open") ask("open", "wss://a.example.test/NAME", "v2,v1", run);
  if (input === "close") ask("close", 1, 3001, "bye");
  return events;
}
export function __exactLocalPump() { return false; }
export function plain() { return 1; }
"#;

type Event = unsafe extern "C" fn(*const c_void, u8, u16, *const u8, usize);

struct Connection {
    head: String,
    out: *const c_void,
    event: Event,
    commands: mpsc::Receiver<String>,
}
// Its context takes events from any thread.
unsafe impl Send for Connection {}

impl Connection {
    fn hear(&self, kind: u8, code: u16, text: &str) {
        unsafe { (self.event)(self.out, kind, code, text.as_ptr(), text.len()) }
    }

    fn command(&self) -> String {
        self.commands.recv_timeout(LIMIT).unwrap()
    }
}

impl Drop for Connection {
    fn drop(&mut self) {
        self.hear(6, 0, "");
    }
}

static CONNECTIONS: (Mutex<Vec<Connection>>, Condvar) = (Mutex::new(vec![]), Condvar::new());

unsafe extern "C" fn open(
    head: *const u8,
    len: usize,
    out: *const c_void,
    event: Event,
) -> *mut c_void {
    let (log, commands) = mpsc::channel::<String>();
    let head = String::from_utf8(slice::from_raw_parts(head, len).into()).unwrap();
    CONNECTIONS.0.lock().unwrap().push(Connection {
        head,
        out,
        event,
        commands,
    });
    CONNECTIONS.1.notify_all();
    Box::into_raw(Box::new(log)).cast()
}

unsafe extern "C" fn control(log: *mut c_void, kind: u8, code: u16, data: *const u8, len: usize) {
    let log = log.cast::<mpsc::Sender<String>>();
    let text = String::from_utf8_lossy(slice::from_raw_parts(data, len));
    let _ = (*log).send(match kind {
        0 => format!("send {text}"),
        1 => format!("send {len} bytes"),
        2 => "read".into(),
        3 => format!("close {code} {text}"),
        _ => "free".into(),
    });
    if kind == 4 {
        drop(Box::from_raw(log));
    }
}

struct Window {
    worker: Worker,
    batch: Batch,
    name: &'static str,
    woken: mpsc::Receiver<bool>,
}

impl Window {
    fn new(name: &'static str, linked: bool) -> Self {
        let grants = ["net.websocket wss://a.example.test".to_owned()];
        let code = compile_module("app.ts", &APP.replace("NAME", name)).unwrap();
        let (wake, woken) = signal();
        let mut worker = Worker::start(
            BootBytes::from(plan().as_slice()),
            code.with_fetch_grants(&grants).bytes,
            String::new(),
            wake,
            actor::Sources("count"),
        )
        .unwrap();
        if linked {
            unsafe {
                exact_actor_socket_install((&mut worker as *mut Worker).cast(), open, control)
            }
        }
        let batch = host(1, SOURCE).batch;
        Self {
            worker,
            batch,
            name,
            woken,
        }
    }

    fn count(&self, input: &str) -> f64 {
        let call = self.batch.iter().find(|call| call.source == "count");
        let mut call = call.unwrap().clone();
        call.args = Value::list(vec![Value::str(input)]).to_bytes();
        let calls = Request::Calls(vec![call], self.worker.scope.capture());
        self.worker.requests.send(calls).unwrap();
        let answers = self.worker.replies.recv_timeout(LIMIT).unwrap();
        let Reply::Called(Ok(bytes)) = &answers[0].1 else {
            panic!("{answers:?}")
        };
        Value::from_bytes(bytes).unwrap().as_number().unwrap()
    }

    fn connect(&self) -> Connection {
        self.count("open");
        let head = format!("wss://a.example.test/{}\nv2\nv1", self.name);
        let connections = CONNECTIONS.0.lock().unwrap();
        let mine = |all: &Vec<Connection>| all.iter().position(|one| one.head == head);
        let (mut connections, _) = CONNECTIONS
            .1
            .wait_timeout_while(connections, LIMIT, |all| mine(all).is_none())
            .unwrap();
        let at = mine(&connections).expect("the socket never opened");
        connections.remove(at)
    }
}

#[test]
fn a_worker_gives_each_socket_event_a_turn() {
    let window = Window::new("talk", true);
    let server = window.connect();
    server.hear(0, 0, "v1");
    server.hear(1, 0, "one");
    server.hear(2, 0, "ab");
    server.hear(3, 0, "echoed");
    let commands = [(); 5].map(|()| server.command());
    let expected = [
        "send open v1",
        "send message one",
        "read",
        "send message [object ArrayBuffer]",
        "read",
    ];
    assert_eq!(commands, expected);
    assert_eq!(window.count("close"), 3.);
    assert_eq!(server.command(), "close 3001 bye");
    server.hear(4, 3001, "bye");
    assert_eq!(server.command(), "free");
    assert_eq!(window.count("read"), 4.);
    drop(window.worker);
    // Only the three calls had answers. Neither events nor send receipts wake the UI.
    for _ in 0..3 {
        assert!(!window.woken.recv_timeout(LIMIT).unwrap());
    }
    assert_eq!(
        window.woken.recv_timeout(LIMIT),
        Err(mpsc::RecvTimeoutError::Disconnected)
    );
}

#[test]
fn a_message_that_will_not_fit_ends_the_reads() {
    let window = Window::new("full", true);
    let server = window.connect();
    server.hear(0, 0, "v1");
    assert_eq!(server.command(), "send open v1");
    assert_eq!(window.count("fill"), 1.);
    server.hear(2, 0, &"a".repeat(1 << 20));
    assert_eq!(server.command(), "close 1009 ");
    server.hear(1, 0, "late");
    server.hear(4, 1009, "");
    assert_eq!(server.command(), "free");
    assert_eq!(window.count("read"), 3.);
}

#[test]
fn a_reset_closes_the_sockets_and_drops_the_message_that_waits() {
    let mut window = Window::new("reset", true);
    let server = window.connect();
    server.hear(0, 0, "");
    assert_eq!(server.command(), "send open ");
    // Navigation moves first, then the message arrives, and then the worker hears of the reset.
    window.worker.scope.advance(1);
    server.hear(1, 0, "late");
    let reset = Request::Reset(window.worker.scope.clone());
    window.worker.requests.send(reset).unwrap();
    // The old client would have answered before the close.
    assert_eq!(server.command(), "close 1000 ");
    assert_eq!(window.count("read"), 0.);
    server.hear(1, 0, "later");
    server.hear(4, 1000, "");
    let commands = std::iter::from_fn(|| server.commands.recv_timeout(LIMIT).ok());
    let commands: Vec<_> = commands.collect();
    assert!(!commands.iter().any(|c| c.starts_with("send")));
    assert_eq!(commands.last().unwrap(), "free");
    assert_eq!(window.count("read"), 0.);
}

#[test]
fn a_closed_window_closes_its_sockets() {
    let window = Window::new("window", true);
    let server = window.connect();
    drop(window);
    assert_eq!(server.command(), "close 1000 ");
    assert_eq!(server.command(), "free");
    server.hear(1, 0, "late");
}

#[test]
fn a_build_without_the_transport_fails_the_socket() {
    let window = Window::new("unlinked", false);
    window.count("open");
    // The failure is already in the queue. It runs `error` and `close`.
    assert_eq!(window.count("read"), 2.);
}
