//! `event_streams` in the packaged page, from a server of the test (LLP 1016.000 D11).
#![cfg(feature = "streams")]
mod support;
use exact_windows_api::{describe, App};
use std::{
    io::{BufRead, BufReader, ErrorKind, Read, Write},
    net::{TcpListener, TcpStream},
    path::Path,
    time::Duration,
};
use support::*;

const PAGE: &str = r#"type Edit = { text: string }
source edits() -> Edit:
  url "http://ADDRESS/edits"
  header "Authorization" "Bearer x"
component App:
  state live = true
  state log = ""
  resource event = edits() when live as shape Edit else empty()
  action opened:
    log = log + "open "
  action record:
    log = log + event.text + " "
  action toggle:
    live = !live
  view:
    column align-items="start":
      button "Toggle" press=toggle testId="toggle"
      text `log: ${log}`
"#;

fn accept(server: &TcpListener) -> TcpStream {
    let (socket, _) = server.accept().unwrap();
    socket
        .set_read_timeout(Some(Duration::from_secs(20)))
        .unwrap();
    let lines = BufReader::new(&socket).lines().map(Result::unwrap);
    let lines: Vec<_> = lines.take_while(|line| !line.is_empty()).collect();
    assert_eq!(lines[0], "GET /edits HTTP/1.1");
    let sent = |line: &str| lines.iter().any(|l| l.eq_ignore_ascii_case(line));
    assert!(sent("authorization: bearer x") && sent("accept: text/event-stream"));
    socket
}

#[test]
fn the_page_shows_each_event_and_closes_the_connection_with_its_gate() {
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let address = server.local_addr().unwrap().to_string();
    let plan = contract::compile(&PAGE.replace("ADDRESS", &address)).unwrap();
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../apps/apple-images");
    let app = App {
        streams: "event record opened - 60000 1 0".into(),
        ..describe(&root, false).unwrap()
    };
    let mut page = Page::open(|wake| begin(&root, app, plan, |_| (), wake));
    let mut socket = accept(&server);
    let head = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n\r\n";
    socket.write_all(head.as_bytes()).unwrap();
    page.says("log: open ");
    // The second event ends in another packet.
    let sent = b"data: {\"text\":\"one\"}\n\ndata: {\"text\":\"two\"}\n";
    socket.write_all(sent).unwrap();
    page.says("log: open one ");
    socket.write_all(b"\n").unwrap();
    page.says("log: open one two ");
    click(&mut page.display, "toggle");
    let end = socket.read(&mut [0]);
    assert!(end.map_or_else(|e| e.kind() == ErrorKind::ConnectionReset, |n| n == 0));
    click(&mut page.display, "toggle");
    accept(&server).write_all(head.as_bytes()).unwrap();
    page.says("log: open one two open ");
}

/// The frames themselves are tested beside the client that both desktop hosts share.
#[cfg(feature = "sockets")]
#[test]
fn the_page_subscribes_on_its_websocket_and_closes_it_with_its_gate() {
    use base64::Engine;
    let page = PAGE
        .replace(
            "component App:",
            "source say(text: string) -> bool:\n  socket edits\n  body json\ncomponent App:\n  mutation said as shape bool",
        )
        .replace("http://", "ws://")
        .replace("log + \"open \"", "log + \"open \"\n    send said = say(\"hello\")");
    let server = TcpListener::bind("127.0.0.1:0").unwrap();
    let address = server.local_addr().unwrap().to_string();
    let plan = contract::compile(&page.replace("ADDRESS", &address)).unwrap();
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../apps/apple-images");
    let app = App {
        streams: "event record opened - 60000 1 socket".into(),
        ..describe(&root, false).unwrap()
    };
    let mut page = Page::open(|wake| begin(&root, app, plan, |_| (), wake));
    let (mut socket, _) = server.accept().unwrap();
    let wait = Some(Duration::from_secs(20));
    socket.set_read_timeout(wait).unwrap();
    let lines = BufReader::new(&socket).lines().map(Result::unwrap);
    let lines: Vec<_> = lines.take_while(|line| !line.is_empty()).collect();
    assert_eq!(lines[0], "GET /edits HTTP/1.1");
    assert!(lines.iter().any(|line| line == "Authorization: Bearer x"));
    let key = lines
        .iter()
        .find_map(|l| l.strip_prefix("Sec-WebSocket-Key: "));
    let proof = format!("{}258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key.unwrap());
    let proof = ring::digest::digest(&ring::digest::SHA1_FOR_LEGACY_USE_ONLY, proof.as_bytes());
    let proof = base64::engine::general_purpose::STANDARD.encode(proof);
    let head = format!("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {proof}\r\n\r\n");
    socket.write_all(head.as_bytes()).unwrap();
    page.says("log: open ");
    let receive = |length: usize| {
        let mut frame = vec![0; 6 + length];
        (&socket).read_exact(&mut frame).unwrap();
        let (head, body) = frame.split_at(6);
        let body: Vec<_> = (body.iter().zip(head[2..].iter().cycle()))
            .map(|(byte, mask)| byte ^ mask)
            .collect();
        (head[0], body)
    };
    assert_eq!(receive(16), (0x81, br#"{"text":"hello"}"#.into()));
    (&socket).write_all(b"\x81\x0e{\"text\":\"one\"}").unwrap();
    page.says("log: open one ");
    click(&mut page.display, "toggle");
    assert_eq!(receive(2), (0x88, vec![0x03, 0xe8]));
}
