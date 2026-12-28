//! `request … as NAME` against a server that signs people in with a cookie.
use std::io::{BufRead, BufReader, Read, Write};
use std::net::{TcpListener, TcpStream};
use std::process::{Command, Output};
use std::sync::mpsc::{channel, Receiver, Sender};
use std::time::Duration;

const SESSION: &str = "session=fixture-session-value";

/// Answers until the process ends, and reports the target, `Cookie` and `Authorization` of each request.
fn server() -> (String, Receiver<[String; 3]>) {
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    let (seen, requests) = channel();
    std::thread::spawn(move || {
        for connection in listener.incoming() {
            answer(connection.unwrap(), &seen);
        }
    });
    (origin, requests)
}

fn answer(mut connection: TcpStream, seen: &Sender<[String; 3]>) {
    connection
        .set_read_timeout(Some(Duration::from_secs(5)))
        .unwrap();
    let mut reader = BufReader::new(&connection);
    let [mut target, mut cookie, mut authorization] = [const { String::new() }; 3];
    let mut length = 0;
    loop {
        let mut line = String::new();
        assert_ne!(reader.read_line(&mut line).unwrap(), 0);
        let line = line.trim_end();
        if line.is_empty() {
            break;
        }
        match line.split_once(": ") {
            _ if target.is_empty() => target = line.split(' ').nth(1).unwrap().into(),
            Some((name, value)) => match name.to_ascii_lowercase().as_str() {
                "cookie" => cookie = value.into(),
                "authorization" => authorization = value.into(),
                "content-length" => length = value.parse().unwrap(),
                _ => {}
            },
            None => {}
        }
    }
    reader.read_exact(&mut vec![0; length]).unwrap();
    let (status, cookies) = match target.as_str() {
        "/sign-in" => (
            "204 No Content",
            format!(
                "Set-Cookie: {SESSION}; Path=/; Secure; HttpOnly\r\n\
                 Set-Cookie: admin=1; Path=/admin\r\n\
                 Set-Cookie: old=1; Path=/; Max-Age=0\r\n"
            ),
        ),
        _ if cookie == SESSION => ("201 Created", String::new()),
        _ => ("401 Unauthorized", String::new()),
    };
    write!(
        connection,
        "HTTP/1.1 {status}\r\n{cookies}Content-Length: 0\r\nConnection: close\r\n\r\n"
    )
    .unwrap();
    seen.send([target, cookie, authorization]).unwrap();
}

fn run(origin: &str, tests: &str, arguments: &[&str]) -> Output {
    let app = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| std::fs::write(app.path().join(name), text).unwrap();
    write("app.contract", "component App:\n  view:\n    text \"OK\"\n");
    write("app.test.contract", tests);
    Command::new(env!("CARGO_BIN_EXE_exact"))
        .current_dir(app.path())
        .env("EXACT_TEST_SERVER", origin)
        .env("EXACT_TEST_PERSONAS", r#"{"courier":"fixture-courier"}"#)
        .arg("test")
        .args(arguments)
        .output()
        .unwrap()
}

#[test]
fn each_name_keeps_its_cookies_for_one_test() {
    let (origin, requests) = server();
    let tests = r#"test "A shopper sees the order":
  request POST "/sign-in" {"user": "ada", "password": "fixture"} as shopper
  request POST "/orders" {"item": "Tea"} as shopper expect 201
  request POST "/orders" {"item": "Tea"} as courier expect 401
  request POST "/orders" {"item": "Tea"} expect 401
  reload
  request POST "/orders" {"item": "Tea"} as shopper expect 201
  request POST "/sign-in" as courier
  request POST "/orders" {"item": "Tea"} as courier expect 201
  expect no requests

test "The next test starts signed out":
  request POST "/orders" {"item": "Tea"} as shopper expect 401

test "A request without a name keeps no cookie":
  request POST "/sign-in"
  request POST "/orders" {"item": "Tea"} expect 401
"#;
    let out = run(&origin, tests, &[]);
    assert!(
        out.status.success(),
        "{}{}",
        String::from_utf8_lossy(&out.stdout),
        String::from_utf8_lossy(&out.stderr)
    );
    let courier = "Bearer fixture-courier";
    let want = [
        ["/sign-in", "", ""],
        ["/orders", SESSION, ""],
        ["/orders", "", courier],
        ["/orders", "", ""],
        ["/orders", SESSION, ""],
        ["/sign-in", "", courier],
        ["/orders", SESSION, courier],
        ["/orders", "", ""],
        ["/sign-in", "", ""],
        ["/orders", "", ""],
    ];
    assert_eq!(requests.try_iter().collect::<Vec<_>>(), want);
}

#[test]
fn a_failed_request_names_its_cookies_without_their_values() {
    let (origin, _requests) = server();
    let tests = r#"test "A second order is refused":
  request POST "/sign-in" as shopper
  request POST "/orders" as shopper expect 409
"#;
    for arguments in [&[][..], &["--json"]] {
        let out = run(&origin, tests, arguments);
        assert!(!out.status.success());
        let said = [out.stdout, out.stderr].concat();
        let said = String::from_utf8_lossy(&said);
        assert!(
            said.contains("received 201. The request as shopper sent these cookies: session"),
            "{said}"
        );
        assert!(!said.contains("fixture-session-value"), "{said}");
    }
}
