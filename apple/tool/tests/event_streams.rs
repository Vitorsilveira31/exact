//! iOS apps that follow a declared stream (LLP 1016.000 D9, D13).
#![cfg(target_os = "macos")]

#[path = "support/socket.rs"]
mod socket;

use exact_apple_tool::{build, simulator::simctl, simulator::Simulator};
use std::io::{ErrorKind, Read, Write};
use std::net::{TcpListener, TcpStream};
use std::time::{Duration, Instant};

/// Covers the launch of a new simulator's first app.
const LIMIT: Duration = Duration::from_secs(120);

/// The head of a request. It fails if the app sends none in time.
fn request(listener: &TcpListener) -> (TcpStream, String) {
    listener.set_nonblocking(true).unwrap();
    let limit = Instant::now() + LIMIT;
    let mut stream = loop {
        match listener.accept() {
            Ok((stream, _)) => break stream,
            Err(error) if error.kind() == ErrorKind::WouldBlock => {
                assert!(Instant::now() < limit, "the app sent no request");
                std::thread::sleep(Duration::from_millis(10));
            }
            Err(error) => panic!("{error}"),
        }
    };
    stream.set_nonblocking(false).unwrap();
    stream.set_read_timeout(Some(LIMIT)).unwrap();
    let mut head = Vec::new();
    while !head.ends_with(b"\r\n\r\n") {
        let mut byte = [0];
        stream.read_exact(&mut byte).unwrap();
        head.push(byte[0]);
    }
    (stream, String::from_utf8(head).unwrap().to_lowercase())
}

/// Without a button or a timer, an app takes the archive that otherwise only sends requests.
/// The server keeps the second event until the app has asked for `/heard`, which it does once it
/// has the first. The second event closes the gate, so a client that leaves has read it.
fn reads(
    name: &str,
    header: &str,
    media: &'static str,
    events: [&'static str; 2],
) -> exact_apple_tool::Result<()> {
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let app = tempfile::tempdir().unwrap();
    let source = app.path().join("app.contract");
    std::fs::write(
        app.path().join("app.json"),
        r#"{"app":{"id":"dev.exact.live","name":"Live"},
            "event_streams":{"event":{"on_event":"record","idle_ms":3600000}}}"#,
    )
    .unwrap();
    std::fs::write(
        &source,
        app_source(&listener.local_addr().unwrap().to_string(), header),
    )
    .unwrap();
    let options = build::Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let product = build::build_app_core_from(options, "live", &source)?;
    let server = std::thread::spawn(move || {
        let (mut stream, head) = request(&listener);
        assert!(head.starts_with("get /events "), "{head}");
        let accepted: Vec<_> = (head.lines())
            .filter_map(|line| line.strip_prefix("accept:"))
            .map(str::trim)
            .collect();
        assert_eq!(accepted, [media]);
        let answer = format!("HTTP/1.1 200 OK\r\nContent-Type: {media}\r\n\r\n");
        stream.write_all(answer.as_bytes()).unwrap();
        stream.write_all(events[0].as_bytes()).unwrap();
        let (mut heard, head) = request(&listener);
        assert!(head.starts_with("get /heard "), "{head}");
        heard
            .write_all(b"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 4\r\nConnection: close\r\n\r\n\"ok\"")
            .unwrap();
        stream.write_all(events[1].as_bytes()).unwrap();
        assert_eq!(stream.read(&mut [0]).unwrap(), 0);
    });
    let mut device = Simulator::fresh_named(name)?;
    device.install(&product)?;
    let pid = device.start(&product, &[])?;
    server.join().unwrap();
    device.stop(pid)?;
    device.delete()
}

fn app_source(address: &str, header: &str) -> String {
    format!(
        r#"source events() -> string:
  url "http://{address}/events"
{header}source heard() -> string:
  url "http://{address}/heard"
component App:
  state live = true
  state first = false
  resource event = events() when live as shape string else empty()
  resource answer = heard() when first as shape string else empty()
  action record:
    first = true
    live = event != "stop"
  view:
    column:
      text event
      text answer
"#
    )
}

#[test]
#[ignore = "builds an iOS app and requires a simulator"]
fn an_app_with_a_stream_and_no_input_reads_its_events() -> exact_apple_tool::Result<()> {
    let events = ["data: \"go\"\n\n", "data: \"stop\"\n\n"];
    reads("event-streams", "", "text/event-stream", events)
}

/// A line of a few bytes must reach the app before the server sends the next one.
#[test]
#[ignore = "builds an iOS app and requires a simulator"]
fn an_app_reads_each_line_of_ndjson_as_it_arrives() -> exact_apple_tool::Result<()> {
    let header = "  header \"Accept\" \"application/x-ndjson\"\n";
    let lines = ["\"go\"\n", "\"stop\"\n"];
    reads("ndjson-streams", header, "application/x-ndjson", lines)
}

const FEED: &str = r#"source book() -> number:
  url "ws://ADDRESS/feed"
source tell(price: number, ends: number) -> bool:
  socket book
  body json
component App:
  state ends = 0
  state down = false
  resource last = book() as shape number?
  mutation told as shape bool queue
  action opened:
    send told = tell(0, ends)
  action record:
    send told = tell(last ?? 0, ends)
  action closed:
    ends = ends + 1
    down = true
  action again:
    down = false
    refresh last
  task retry when down:
    after(200, again)
  view:
    text "{last ?? 0}"
"#;

/// The app tells the server of each connection and price, and of the ends that it saw.
/// The server answers pings throughout, so only a suspended app can lose its connection.
#[test]
#[ignore = "builds an iOS app and requires a simulator"]
fn a_suspended_app_ends_its_socket_once_on_return() -> exact_apple_tool::Result<()> {
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let app = tempfile::tempdir().unwrap();
    let source = app.path().join("app.contract");
    let address = listener.local_addr().unwrap().to_string();
    std::fs::write(&source, FEED.replace("ADDRESS", &address)).unwrap();
    let manifest = r#"{"app":{"id":"dev.exact.feed","name":"Feed"},
        "grants":["net.websocket ws://ADDRESS"],
        "event_streams":{"last":{"on_open":"opened","on_event":"record","on_end":"closed","idle_ms":4000}}}"#;
    let manifest = manifest.replace("ADDRESS", &address);
    std::fs::write(app.path().join("app.json"), manifest).unwrap();
    let options = build::Options {
        simulator: true,
        development: true,
        reference: false,
    };
    let product = build::build_app_core_from(options, "feed", &source)?;

    let (heard, hears) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        for (at, stream) in listener.incoming().flatten().enumerate() {
            let heard = heard.clone();
            std::thread::spawn(move || follow(stream, |text| heard.send((at, text)).unwrap()));
        }
    });
    let next = |seconds| hears.recv_timeout(Duration::from_secs(seconds));
    let told = |at, price, ends| Ok((at, format!(r#"{{"ends":{ends},"price":{price}}}"#)));

    let mut device = Simulator::fresh_named("d2a-socket-apple")?;
    device.install(&product)?;
    let pid = device.start(&product, &[])?;
    for price in [0, 10, 11] {
        assert_eq!(next(60), told(0, price, 0));
    }
    // Three idle times pass without a message.
    assert!(next(12).is_err());
    simctl(&["launch", &device.id, "com.apple.Preferences"])?;
    assert!(next(20).is_err());
    simctl(&["launch", &device.id, &product.identifier])?;
    for price in [0, 10, 11] {
        assert_eq!(next(20), told(1, price, 1));
    }
    assert!(next(6).is_err());
    device.stop(pid)?;
    device.delete()
}

/// Send two prices after the first message, report each message and answer each ping.
fn follow(mut stream: std::net::TcpStream, heard: impl Fn(String)) {
    let request = socket::Request::read(&mut stream).unwrap();
    assert_eq!(request.path, "/feed");
    request.accept(&mut stream, "").unwrap();
    let mut prices = ["10", "11"].into_iter();
    while let Ok((kind, body)) = socket::receive(&mut stream) {
        if kind == socket::TEXT {
            heard(String::from_utf8(body).unwrap());
            for price in prices.by_ref() {
                socket::send(&mut stream, socket::TEXT, price.as_bytes()).unwrap();
            }
        } else if kind == socket::CLOSE {
            break;
        } else if kind == socket::PING {
            let _ = socket::send(&mut stream, socket::PONG, &body);
        }
    }
}
