use super::*;
use crate::Host;
use std::{
    io::{BufRead, BufReader, Write},
    net::{TcpListener, TcpStream},
    time::{Duration, Instant},
};

const WAIT: Duration = Duration::from_secs(10);

/// The path a request asks for, and its connection.
fn receive(server: &TcpListener) -> (String, TcpStream) {
    let (path, _, stream) = receive_client(server);
    (path, stream)
}

/// As [`receive`], with the client that the request names.
fn receive_client(server: &TcpListener) -> (String, Option<String>, TcpStream) {
    let (stream, _) = server.accept().unwrap();
    stream.set_read_timeout(Some(WAIT)).unwrap();
    let mut lines = BufReader::new(&stream).lines().map(Result::unwrap);
    let path = lines.next().unwrap().split(' ').nth(1).unwrap().to_owned();
    let mut client = None;
    for line in lines.take_while(|line| !line.is_empty()) {
        let (name, value) = line.split_once(": ").unwrap();
        if name.eq_ignore_ascii_case(exact_linux_api::LOOPBACK_CLIENT_HEADER) {
            assert_eq!(client.replace(value.to_owned()), None);
        }
    }
    (path, client, stream)
}

/// The carrier here gives up sooner than either server answer, and only a declared
/// `timeout` makes it wait (LLP 1162.002 D6).
#[test]
fn a_transfer_waits_for_its_sources_timeout() {
    let server = TcpListener::bind(("127.0.0.1", 0)).unwrap();
    let at = server.local_addr().unwrap();
    let plan = contract::compile(&format!(
        r#"type Word = {{ word: string }}

source plain() -> Word:
  url "http://{at}/plain"

source patient() -> Word:
  url "http://{at}/patient"
  timeout 60000

component App:
  resource first = plain() as shape Word else empty()
  resource second = patient() as shape Word else empty()
  view:
    column:
      text (failed(first) ? "failed" : first.word) testId="plain"
      text (failed(second) ? "failed" : second.word) testId="patient"
"#
    ))
    .unwrap();
    let hasty: ureq::Agent = ureq::Agent::config_builder()
        .timeout_global(Some(Duration::from_millis(300)))
        .build()
        .into();
    let reads = Reads::workers(&hasty, 2, 2, response).unwrap();
    let mut host: Host<(), Reads> = Host::boot(plan, "/", (), reads, (256, 144)).unwrap();
    let (wake, woken) = mpsc::channel();
    host.wake_with(Box::new(move || {
        let _ = wake.send(());
    }));
    let mut held = [receive(&server), receive(&server)];
    let deadline = Instant::now() + WAIT;
    let until = |host: &mut Host<(), Reads>, name: &str, shown: &str| loop {
        host.settle().unwrap();
        host.frame().unwrap();
        if host.text(name).as_deref() == Some(shown) {
            break;
        }
        let left = deadline.saturating_duration_since(Instant::now());
        (woken.recv_timeout(left)).unwrap_or_else(|_| panic!("{name}: {:?}", host.text(name)));
    };
    until(&mut host, "plain", "failed");
    let (_, patient) = held
        .iter_mut()
        .find(|(path, _)| path == "/patient")
        .unwrap();
    patient
        .write_all(b"HTTP/1.1 200 OK\r\nContent-Length: 14\r\n\r\n{\"word\":\"yes\"}")
        .unwrap();
    until(&mut host, "patient", "yes");
}

#[cfg(feature = "web-writes")]
#[derive(Default)]
struct Memory(Option<Vec<u8>>);

#[cfg(feature = "web-writes")]
impl crate::record::Record for Memory {
    fn read(&self) -> Result<Option<Vec<u8>>, String> {
        Ok(self.0.clone())
    }

    fn write(&mut self, value: Vec<u8>) -> Result<(), String> {
        self.0 = Some(value);
        Ok(())
    }
}

/// A read, a JSON read and a write leave by three paths of the carrier (LLP 1231.000 D7).
/// This window has not passed admission, so the carrier meets each header as written.
#[cfg(feature = "web-writes")]
fn requests(origin: &str, name: &str, value: &str) -> Host<(), crate::sends::Sends> {
    let plan = contract::compile(&format!(
        r#"source read() -> number:
  url "{origin}/read"
  header "{name}" "{value}"

source ask(query: string) -> number:
  url "{origin}/ask"
  method "POST"
  header "{name}" "{value}"
  body json

source write() -> number:
  url "{origin}/write"
  method "PATCH"
  header "{name}" "{value}"

component App:
  resource count = read() as shape number
  resource asked = ask("query {{ count }}") as shape number
  mutation written as shape number
  action save:
    send written = write()
  view:
    column:
      text (match failure(count) {{ case some(f) => f.code, case none => "" }}) testId="read"
      text (match failure(asked) {{ case some(f) => f.code, case none => "" }}) testId="ask"
      text (match failure(written) {{ case some(f) => f.code, case none => "" }}) testId="write"
      button "Save" press=save testId="save"
"#
    ))
    .unwrap();
    let service = crate::sends::Service::over(Box::new(Memory::default()), &plan).unwrap();
    let carrier = service
        .window(1, |_| (), Default::default(), || ())
        .unwrap();
    let mut host = Host::boot(plan, "/", (), carrier, (256, 144)).unwrap();
    host.frame().unwrap();
    host
}

#[cfg(feature = "web-writes")]
#[test]
fn each_request_to_a_loopback_service_names_its_client() {
    let server = TcpListener::bind(("127.0.0.1", 0)).unwrap();
    let origin = format!("http://{}", server.local_addr().unwrap());
    let mut host = requests(&origin, "X-Exact-Loopback-Client", "mail-reader");
    let named = || {
        let (path, client, mut stream) = receive_client(&server);
        stream
            .write_all(b"HTTP/1.1 200 OK\r\nContent-Length: 1\r\n\r\n1")
            .unwrap();
        assert_eq!(client.as_deref(), Some("mail-reader"), "{path}");
        path
    };
    let mut loaded = [named(), named()];
    loaded.sort();
    assert_eq!(loaded, ["/ask", "/read"]);
    host.press(host.find("save").unwrap()).unwrap();
    assert_eq!(named(), "/write");
}

#[cfg(feature = "web-writes")]
#[test]
fn the_carrier_refuses_a_header_that_admission_refuses() {
    let server = TcpListener::bind(("127.0.0.1", 0)).unwrap();
    let at = server.local_addr().unwrap();
    for (scheme, name, value) in [
        ("http", "X-Exact-Loopback-Client", "two words"),
        ("https", "X-Exact-Loopback-Client", "mail-reader"),
        ("http", "X-Key", "k"),
    ] {
        let mut host = requests(&format!("{scheme}://{at}"), name, value);
        host.press(host.find("save").unwrap()).unwrap();
        host.settle().unwrap();
        host.frame().unwrap();
        let shown = ["read", "ask", "write"].map(|id| host.text(id).unwrap_or_default());
        assert_eq!(shown, ["refused"; 3], "{scheme} {name}");
    }
}
