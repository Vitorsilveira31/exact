//! Who a loopback HTTP listener turns away, and what several clients at once get.

use super::*;
use exact_agent_mcp::{ClientInfo, LocalMcpHttp};
use std::io::{ErrorKind, Read, Write};
use std::net::{Ipv4Addr, Ipv6Addr, Shutdown, TcpListener, TcpStream};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::mpsc::channel;
use std::sync::Arc;
use std::time::Duration;

const LIMIT: Duration = Duration::from_secs(20);

type Consent<'a> = &'a dyn Fn(Duration) -> bool;

fn app_json(port: u16) -> String {
    json!({"host":{"macos":{"store":true,"mcpHttp":format!("http://localhost:{port}/mcp")}}})
        .to_string()
}

struct Local {
    server: Option<LocalMcpHttp>,
    port: u16,
    token: String,
}

impl Local {
    fn new(
        mut open: impl FnMut(Consent<'_>) -> Option<McpSession<InMemoryHost>> + Clone + Send + 'static,
    ) -> Self {
        Self::with(MAX_FRAME_BYTES, move |_, cancelled| open(cancelled))
    }

    fn with(
        limit: usize,
        open: impl FnMut(&ClientInfo, Consent<'_>) -> Option<McpSession<InMemoryHost>>
            + Clone
            + Send
            + 'static,
    ) -> Self {
        let token = LocalMcpHttp::new_token().unwrap();
        loop {
            // Another process can take the free port before the listener does.
            let free = TcpListener::bind((Ipv4Addr::LOCALHOST, 0)).unwrap();
            let port = free.local_addr().unwrap().port();
            drop(free);
            let app = app_json(port);
            let options = LocalMcpHttp::options(&app, &token).max_message_bytes(limit);
            match options.bind(open.clone()) {
                Ok(server) => {
                    let six = TcpListener::bind((Ipv6Addr::LOCALHOST, 0)).is_ok();
                    let host = if six { "localhost" } else { "127.0.0.1" };
                    assert_eq!(server.url(), format!("http://{host}:{port}/mcp"));
                    return Self {
                        server: Some(server),
                        port,
                        token,
                    };
                }
                Err(e) => assert_eq!(e.kind(), ErrorKind::AddrInUse, "{e}"),
            }
        }
    }

    fn notes() -> Self {
        Self::new(|_| Some(notes()))
    }

    fn connect(&self) -> TcpStream {
        let stream = TcpStream::connect((Ipv4Addr::LOCALHOST, self.port)).unwrap();
        stream.set_read_timeout(Some(LIMIT)).unwrap();
        stream
    }

    fn host(&self) -> String {
        format!("Host: localhost:{}", self.port)
    }

    fn bearer(&self) -> String {
        format!("Authorization: Bearer {}", self.token)
    }

    /// Send a request with exactly these headers.
    fn raw(&self, line: &str, headers: &[&str], body: &str) -> Answer {
        let head = [&[line], headers].concat().join("\r\n");
        exchange(self.connect(), &format!("{head}\r\n\r\n{body}"))
    }

    fn message(&self, headers: &[&str], message: &Value) -> Answer {
        let body = message.to_string();
        let (host, bearer) = (self.host(), self.bearer());
        let length = format!("Content-Length: {}", body.len());
        let common: [&str; 4] = [&host, &bearer, "Content-Type: application/json", &length];
        self.raw("POST /mcp HTTP/1.1", &[&common, headers].concat(), &body)
    }

    fn initialize(&self) -> String {
        let answer = self.message(&[], &call("initialize", json!({})));
        assert_eq!(answer.status, 200, "{answer:?}");
        let session = answer.header("Mcp-Session-Id").unwrap();
        assert!(session.len() >= 32 && session.bytes().all(|b| b.is_ascii_graphic()));
        format!("Mcp-Session-Id: {session}")
    }
}

#[derive(Debug)]
struct Answer {
    status: u16,
    head: String,
    body: String,
}

impl Answer {
    fn header(&self, name: &str) -> Option<&str> {
        self.head.lines().find_map(|line| {
            let (key, value) = line.split_once(": ")?;
            key.eq_ignore_ascii_case(name).then_some(value)
        })
    }

    fn json(&self) -> Value {
        serde_json::from_str(&self.body).unwrap()
    }
}

fn exchange(mut stream: TcpStream, request: &str) -> Answer {
    stream.write_all(request.as_bytes()).unwrap();
    let mut reply = String::new();
    stream.read_to_string(&mut reply).unwrap();
    let (head, body) = reply.split_once("\r\n\r\n").unwrap();
    Answer {
        status: head[9..12].parse().unwrap(),
        head: head.into(),
        body: body.into(),
    }
}

fn call(method: &str, params: Value) -> Value {
    json!({"jsonrpc":"2.0","id":7,"method":method,"params":params})
}

fn notes() -> McpSession<InMemoryHost> {
    let mut session = note_session(test_manifest());
    session.host_mut().seed_note("n1", "Draft", "open");
    session
}

/// Counts the clients that reach the app's own code.
fn counted() -> (Local, Arc<AtomicUsize>) {
    let count = Arc::new(AtomicUsize::new(0));
    let seen = count.clone();
    let local = Local::new(move |_| {
        seen.fetch_add(1, Ordering::SeqCst);
        Some(notes())
    });
    (local, count)
}

#[test]
fn seeded_http_answers_a_client_while_another_waits_for_consent() {
    let (asked, ask) = channel();
    let (allow, allowed) = channel::<()>();
    let allowed = Arc::new(std::sync::Mutex::new(allowed));
    let first = Arc::new(AtomicUsize::new(0));
    let local = Local::new(move |_| {
        if first.fetch_add(1, Ordering::SeqCst) == 1 {
            asked.send(()).unwrap();
            allowed.lock().unwrap().recv_timeout(LIMIT).unwrap();
        }
        Some(notes())
    });
    let one = local.initialize();
    std::thread::scope(|scope| {
        let two = scope.spawn(|| local.initialize());
        ask.recv_timeout(LIMIT).unwrap();
        let args =
            json!({"name":"invoke","arguments":{"operation":"checkNote","args":{"id":"n1"}}});
        let answer = local.message(&[&one], &call("tools/call", args));
        assert_eq!(answer.json()["result"]["structuredContent"]["ok"], true);
        allow.send(()).unwrap();
        let two = two.join().unwrap();
        assert_ne!(one, two);

        // Ending one session leaves the other open.
        let (host, bearer) = (local.host(), local.bearer());
        let ended = local.raw("DELETE /mcp HTTP/1.1", &[&host, &bearer, &one], "");
        assert_eq!((ended.status, ended.body.as_str()), (204, ""));
        assert_eq!(
            local
                .message(&[&one], &call("tools/list", json!({})))
                .status,
            404
        );
        let list = local.message(&[&two], &call("tools/list", json!({})));
        assert_eq!(
            list.json()["result"]["tools"],
            json!(mcp_progressive_tools())
        );
    });
}

#[test]
fn seeded_http_follows_the_streamable_transport() {
    let local = Local::notes();
    let session = local.initialize();
    let note = json!({"jsonrpc":"2.0","method":"notifications/initialized"});
    let accepted = local.message(&[&session], &note);
    assert_eq!((accepted.status, accepted.body.as_str()), (202, ""));
    let version = |v: &str| {
        let version = format!("MCP-Protocol-Version: {v}");
        local
            .message(&[&session, &version], &call("ping", json!({})))
            .status
    };
    assert_eq!((version("2025-03-26"), version("2024-11-05")), (200, 400));
    let list = call("tools/list", json!({}));
    assert_eq!(local.message(&[], &list).status, 400);
    assert_eq!(local.message(&["Mcp-Session-Id: guess"], &list).status, 404);
    let (host, bearer) = (local.host(), local.bearer());
    let stream = local.raw("GET /mcp HTTP/1.1", &[&host, &bearer], "");
    assert_eq!(
        (stream.status, stream.header("Allow")),
        (405, Some("POST, DELETE"))
    );
    assert_eq!(
        local
            .raw("GET /other HTTP/1.1", &[&host, &bearer], "")
            .status,
        404
    );

    // A client can wait to be told that its header was accepted before it sends the body.
    let body = call("ping", json!({})).to_string();
    let mut slow = local.connect();
    write!(
        slow,
        "POST /mcp HTTP/1.1\r\n{host}\r\n{bearer}\r\n{session}\r\nContent-Type: application/json; charset=utf-8\r\nExpect: 100-continue\r\nContent-Length: {}\r\n\r\n",
        body.len()
    )
    .unwrap();
    let mut go = [0; 25];
    slow.read_exact(&mut go).unwrap();
    assert_eq!(&go, b"HTTP/1.1 100 Continue\r\n\r\n");
    assert_eq!(exchange(slow, &body).status, 200);

    // `localhost` can mean either address.
    match TcpStream::connect((Ipv6Addr::LOCALHOST, local.port)) {
        Ok(six) => {
            let request = format!(
                "GET /mcp HTTP/1.1\r\nHost: [::1]:{}\r\n{bearer}\r\n\r\n",
                local.port
            );
            assert_eq!(exchange(six, &request).status, 405);
        }
        Err(_) => assert!(
            TcpListener::bind((Ipv6Addr::LOCALHOST, 0)).is_err(),
            "the machine has ::1 and the listener does not hold it"
        ),
    }
}

#[test]
fn seeded_http_refuses_a_web_page_even_with_the_token() {
    let (local, reached) = counted();
    let body = call("initialize", json!({})).to_string();
    let length = format!("Content-Length: {}", body.len());
    let (host, bearer) = (local.host(), local.bearer());
    let rebound = format!("Host: attacker.example:{}", local.port);
    let other_port = format!("Host: localhost:{}", local.port - 1);
    let both = [host.as_str(), rebound.as_str()];
    let cases: [&[&str]; 9] = [
        &[&host, "Origin: https://attacker.example"],
        // A sandboxed frame or a local file.
        &[&host, "Origin: null"],
        // Another program's page on this machine.
        &[&host, "Origin: http://localhost:3000"],
        &[&host, "Origin: http://localhost"],
        // DNS rebinding.
        &[&rebound],
        &[&other_port],
        &["Host: localhost"],
        &[],
        &both,
    ];
    for headers in cases {
        for method in ["POST", "OPTIONS", "GET"] {
            let common: [&str; 3] = [&bearer, "Content-Type: application/json", &length];
            let line = format!("{method} /mcp HTTP/1.1");
            let answer = local.raw(&line, &[headers, &common].concat(), &body);
            let expected = if headers == both { 400 } else { 403 };
            assert_eq!(answer.status, expected, "{method} {headers:?}");
            // The page may not read the refusal either.
            assert!(!answer.head.to_lowercase().contains("access-control"));
        }
    }
    // A form post needs no permission from the listener, but cannot set this type.
    let form = [host.as_str(), &bearer, "Content-Type: text/plain", &length];
    assert_eq!(local.raw("POST /mcp HTTP/1.1", &form, &body).status, 415);
    assert_eq!(reached.load(Ordering::SeqCst), 0);

    let own = format!("Origin: http://127.0.0.1:{}", local.port);
    assert_eq!(
        local
            .message(&[&own], &call("initialize", json!({})))
            .status,
        200
    );
}

#[test]
fn seeded_http_refuses_another_account_without_the_token() {
    let (local, reached) = counted();
    let session = local.initialize();
    let host = local.host();
    let mut wrong = local.token.clone();
    let last = if wrong.pop() == Some('0') { '1' } else { '0' };
    wrong.push(last);
    let bearer = local.bearer();
    let cases = [
        vec![],
        vec![format!("Authorization: Bearer {wrong}")],
        vec![bearer[..bearer.len() - 1].to_owned()],
        vec![format!("{bearer}0")],
        vec!["Authorization: Bearer ".into()],
        vec![format!("Authorization: Basic {}", local.token)],
        vec![format!("Authorization: {}", local.token)],
    ];
    let body = call("tools/list", json!({})).to_string();
    let length = format!("Content-Length: {}", body.len());
    for case in &cases {
        let mut headers: Vec<&str> =
            vec![&host, &session, "Content-Type: application/json", &length];
        headers.extend(case.iter().map(String::as_str));
        // The path and the method say nothing more to a caller without the token.
        for line in [
            "POST /mcp HTTP/1.1",
            "DELETE /mcp HTTP/1.1",
            "GET / HTTP/1.1",
        ] {
            let answer = local.raw(line, &headers, &body);
            assert_eq!(answer.status, 401, "{line} {case:?}");
            assert_eq!(answer.header("WWW-Authenticate"), Some("Bearer"));
            assert!(!answer.head.contains(&local.token) && !answer.body.contains(&local.token));
        }
    }
    let twice = [
        host.as_str(),
        &bearer,
        "Authorization: Bearer guess",
        &length,
    ];
    assert_eq!(local.raw("POST /mcp HTTP/1.1", &twice, &body).status, 400);
    // None of them ended the session or opened another.
    let list = local.message(&[&session], &call("tools/list", json!({})));
    assert_eq!((list.status, reached.load(Ordering::SeqCst)), (200, 1));
    // The rest of 127/8 answers only a listener on every address.
    #[cfg(target_os = "linux")]
    assert!(TcpStream::connect(("127.0.0.2", local.port)).is_err());
}

#[test]
fn seeded_http_refuses_oversized_and_ambiguous_requests() {
    let local = Local::notes();
    let session = local.initialize();
    let (host, bearer) = (local.host(), local.bearer());
    let send = |length: &[&str], body: &str| {
        let common: [&str; 4] = [&host, &bearer, &session, "Content-Type: application/json"];
        let headers = [&common, length].concat();
        local.raw("POST /mcp HTTP/1.1", &headers, body).status
    };
    // The refusal comes before the body, which no client has to send.
    for length in [
        "Content-Length: 65537",
        "Content-Length: 99999999999999999999999",
    ] {
        assert_eq!(send(&[length], ""), 413);
    }
    // A client that is still sending when the refusal arrives does not see a reset.
    let mut large = local.connect();
    write!(
        large,
        "POST /mcp HTTP/1.1\r\n{host}\r\n{bearer}\r\nContent-Type: application/json\r\nContent-Length: 1048576\r\n\r\n"
    )
    .unwrap();
    let mut status = [0; 12];
    large.read_exact(&mut status).unwrap();
    assert_eq!(&status, b"HTTP/1.1 413");
    for _ in 0..16 {
        large.write_all(&[b'x'; 65_536]).unwrap();
    }
    let ping = call("ping", json!({})).to_string();
    let full = ping.clone() + &" ".repeat(MAX_FRAME_BYTES - ping.len());
    assert_eq!(send(&["Content-Length: 65536"], &full), 200);

    let length = format!("Content-Length: {}", ping.len());
    let chunked = "Transfer-Encoding: chunked";
    assert_eq!(send(&[], &ping), 411);
    assert_eq!(send(&[chunked], "0\r\n\r\n"), 411);
    assert_eq!(send(&[&length, chunked], &ping), 411);
    assert_eq!(send(&[&length, "Content-Length: 1"], &ping), 400);
    assert_eq!(send(&["Content-Length: +5"], &ping), 400);
    assert_eq!(send(&["Content-Length: 4"], "oops"), 400);

    let long = format!("X-Long: {}", "x".repeat(16_384));
    assert_eq!(local.raw("GET /mcp HTTP/1.1", &[&long], "").status, 431);
    // The parser's two bare line feeds must not hide the headers after them.
    let hidden = format!("{host}\r\n{bearer}\n\nOrigin: https://attacker.example");
    assert_eq!(local.raw("GET /mcp HTTP/1.1", &[&hidden], "").status, 400);
}

#[test]
fn seeded_http_takes_larger_messages_only_as_far_as_the_app_allows() {
    let limit = 24 << 20;
    let local = Local::with(limit, |_, _| Some(notes()));
    let session = local.initialize();
    let args = json!({"operation":"checkNote","args":{"id":"x".repeat(limit - 1024)}});
    let large = call("tools/call", json!({"name":"invoke","arguments":args}));
    let answer = local.message(&[&session], &large).json();
    assert_eq!(
        answer["result"]["structuredContent"]["refusal_code"],
        "NOT_FOUND",
        "{:.300}",
        answer.to_string()
    );

    let (host, bearer) = (local.host(), local.bearer());
    let over = format!("Content-Length: {}", limit + 1);
    let json = "Content-Type: application/json";
    let send = |headers: &[&str]| local.raw("POST /mcp HTTP/1.1", headers, "").status;
    assert_eq!(send(&[&host, &bearer, json, &over]), 413);
    // Without the token, nobody makes the app hold a large message.
    let full = format!("Content-Length: {limit}");
    assert_eq!(send(&[&host, json, &full]), 401);

    for wrong in [0, MAX_FRAME_BYTES - 1, (64 << 20) + 1, usize::MAX] {
        let app = app_json(local.port);
        let options = LocalMcpHttp::options(&app, &local.token).max_message_bytes(wrong);
        let error = options.bind(|_, _| Some(notes())).err().unwrap();
        assert_eq!(error.kind(), ErrorKind::InvalidInput, "{wrong}");
    }
}

#[test]
fn seeded_http_consent_names_the_client() {
    let (asked, ask) = channel();
    let local = Local::with(MAX_FRAME_BYTES, move |client, _| {
        asked.send(client.clone()).unwrap();
        Some(notes())
    });
    let name = format!("Ed\u{202e}itor\r\n\u{2028}\u{200b}{}", "x".repeat(200));
    let info = json!({"clientInfo":{"name":name,"version":"1.2\u{0}"}});
    let answer = local.message(&[], &call("initialize", info));
    assert_eq!(answer.status, 200);
    let client = ask.recv_timeout(LIMIT).unwrap();
    assert_eq!(client.name, format!("Editor{}", "x".repeat(122)));
    assert_eq!(client.version, "1.2");
    // A client that says nothing, or something else than text, has no name.
    for params in [json!({}), json!({"clientInfo":{"name":["Editor"]}})] {
        assert_eq!(local.message(&[], &call("initialize", params)).status, 200);
        assert_eq!(ask.recv_timeout(LIMIT).unwrap(), ClientInfo::default());
    }
}

#[test]
fn seeded_http_clients_that_never_finish_do_not_block_others() {
    let mut local = Local::notes();
    let (host, bearer) = (local.host(), local.bearer());
    let mut stalled: Vec<_> = (0..40)
        .map(|_| {
            let mut stream = local.connect();
            write!(stream, "POST /mcp HTTP/1.1\r\n{host}\r\n").unwrap();
            stream
        })
        .collect();
    let session = local.initialize();
    // The oldest gave way. Its read ends without waiting for a deadline.
    assert_eq!(stalled[0].read(&mut [0]).unwrap(), 0);

    // With the token, a request that never ends holds only a connection of its own.
    let mut body = local.connect();
    write!(
        body,
        "POST /mcp HTTP/1.1\r\n{host}\r\n{bearer}\r\nContent-Type: application/json\r\nContent-Length: 10\r\n\r\n{{"
    )
    .unwrap();
    let list = local.message(&[&session], &call("tools/list", json!({})));
    assert_eq!(list.status, 200);

    // Closing the store does not wait for them either.
    let last = stalled.last_mut().unwrap();
    drop(local.server.take());
    assert_eq!(last.read(&mut [0]).unwrap_or(0), 0);
    assert!(TcpStream::connect((Ipv4Addr::LOCALHOST, local.port)).is_err());
}

#[test]
fn seeded_http_answers_sixteen_calls_at_once() {
    let local = Local::notes();
    let session = local.initialize();
    let body = call("ping", json!({})).to_string();
    let mut held: Vec<_> = (0..16)
        .map(|_| {
            let mut stream = local.connect();
            write!(
                stream,
                "POST /mcp HTTP/1.1\r\n{}\r\n{}\r\n{session}\r\nContent-Type: application/json\r\nExpect: 100-continue\r\nContent-Length: {}\r\n\r\n",
                local.host(),
                local.bearer(),
                body.len()
            )
            .unwrap();
            // The call has its place when the listener asks for the body.
            stream.read_exact(&mut [0; 25]).unwrap();
            stream
        })
        .collect();
    let ping = || local.message(&[&session], &call("ping", json!({}))).status;
    assert_eq!(ping(), 503);
    assert_eq!(exchange(held.remove(0), &body).status, 200);
    assert_eq!(ping(), 200);
}

#[test]
fn seeded_http_ends_the_least_recently_used_of_sixteen_sessions() {
    let local = Local::notes();
    let ping = |session: &String| local.message(&[session], &call("ping", json!({}))).status;
    let sessions: Vec<_> = (0..16).map(|_| local.initialize()).collect();
    assert_eq!(ping(&sessions[0]), 200);
    let last = local.initialize();
    assert_eq!(ping(&sessions[1]), 404);
    for open in [&sessions[0], &sessions[2], &last] {
        assert_eq!(ping(open), 200);
    }
}

#[test]
fn seeded_http_names_the_address_it_holds_when_another_program_has_the_other() {
    let Ok(other) = TcpListener::bind((Ipv6Addr::LOCALHOST, 0)) else {
        return;
    };
    let port = other.local_addr().unwrap().port();
    let token = LocalMcpHttp::new_token().unwrap();
    let server = LocalMcpHttp::bind(&app_json(port), &token, |_| Some(notes())).unwrap();
    // `localhost` could take the token to the other program.
    assert_eq!(server.url(), format!("http://127.0.0.1:{port}/mcp"));
    TcpStream::connect((Ipv4Addr::LOCALHOST, port)).unwrap();
}

#[test]
fn seeded_http_consent_ends_with_the_client_or_the_store() {
    let (ended, ends) = channel();
    let (asked, ask) = channel();
    let mut local = Local::new(move |cancelled| {
        asked.send(()).unwrap();
        ended.send(cancelled(LIMIT)).unwrap();
        None
    });
    let body = call("initialize", json!({})).to_string();
    let request = format!(
        "POST /mcp HTTP/1.1\r\n{}\r\n{}\r\nContent-Type: application/json\r\nContent-Length: {}\r\n\r\n{body}",
        local.host(),
        local.bearer(),
        body.len()
    );
    let start = || {
        let mut client = local.connect();
        client.write_all(request.as_bytes()).unwrap();
        ask.recv_timeout(LIMIT).unwrap();
        client
    };
    let client = start();
    // Without a linger time, closing resets the connection.
    rustix::net::sockopt::set_socket_linger(&client, Some(Duration::ZERO)).unwrap();
    drop(client);
    assert!(ends.recv_timeout(LIMIT).unwrap(), "client disconnected");
    let _client = start();
    drop(local.server.take());
    assert!(ends.try_recv().unwrap(), "store closed");

    let refused = Local::new(|_| None);
    let answer = refused.message(&[], &call("initialize", json!({})));
    assert_eq!(
        (answer.status, answer.header("Mcp-Session-Id")),
        (403, None)
    );
}

#[test]
fn seeded_http_answers_a_client_that_closed_its_sending_side() {
    let local = Local::new(|cancelled| (!cancelled(Duration::from_millis(20))).then(notes));
    let body = call("initialize", json!({})).to_string();
    let mut client = local.connect();
    write!(
        client,
        "POST /mcp HTTP/1.1\r\n{}\r\n{}\r\nContent-Type: application/json\r\nContent-Length: {}\r\n\r\n{body}",
        local.host(),
        local.bearer(),
        body.len()
    )
    .unwrap();
    client.shutdown(Shutdown::Write).unwrap();
    assert_eq!(exchange(client, "").status, 200);
}

#[test]
fn seeded_http_listens_only_where_the_app_grants_it() {
    let bind = |app: &str, token: &str| LocalMcpHttp::bind(app, token, |_| Some(notes())).err();
    let token = "t".repeat(32);
    for app in [
        json!({}),
        json!({"host":{"macos":{"store":true,"mcpRelay":true}}}),
        json!({"host":{"linux":{"mcpHttp":"http://localhost:7391/mcp"}}}),
        json!({"host":{"macos":{"mcpHttp":true}}}),
    ] {
        let error = bind(&app.to_string(), &token).unwrap();
        assert_eq!(error.kind(), ErrorKind::PermissionDenied);
        assert!(error.to_string().contains("host.macos.mcpHttp"), "{error}");
    }
    for url in [
        "http://0.0.0.0:7391/mcp",
        "http://203.0.113.5:7391/mcp",
        "https://localhost:7391/mcp",
        "http://localhost:7391",
        "http://localhost/mcp",
        "http://localhost:80/mcp",
        "http://localhost:07391/mcp",
        "http://localhost:73910/mcp",
        "http://localhost:7391@attacker.example/mcp",
    ] {
        let app = json!({"host":{"macos":{"mcpHttp":url}}}).to_string();
        assert_eq!(
            bind(&app, &token).unwrap().kind(),
            ErrorKind::InvalidInput,
            "{url}"
        );
    }
    let open = Local::notes();
    let app = app_json(open.port);
    for weak in ["", "short", &format!("{token}\r\nX: y")] {
        assert_eq!(
            bind(&app, weak).unwrap().kind(),
            ErrorKind::InvalidInput,
            "{weak:?}"
        );
    }
    let busy = bind(&app, &token).unwrap();
    assert_eq!(busy.kind(), ErrorKind::AddrInUse);
    assert!(busy.to_string().contains("mcpHttp"), "{busy}");
}
