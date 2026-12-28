use super::*;
use std::net::Shutdown;

struct Fixture {
    dir: PathBuf,
    addr: std::net::SocketAddr,
    server: Arc<Server>,
}

impl Fixture {
    fn new(name: &str) -> Self {
        Self::with_timeout(name, IO_TIMEOUT)
    }

    fn with_timeout(name: &str, io_timeout: Duration) -> Self {
        let dir = PathBuf::from(format!("/tmp/exss-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        let app = dir.join("app");
        let site = dir.join("site");
        let scratch = dir.join("scratch");
        std::fs::create_dir_all(&app).unwrap();
        std::fs::create_dir_all(&site).unwrap();
        std::fs::write(app.join("app.contract"), "view Main {}\n").unwrap();
        std::fs::write(
            site.join("index.html"),
            "<!doctype html><html><head></head><body>ok</body></html>",
        )
        .unwrap();
        std::fs::write(site.join("404.html"), "missing").unwrap();
        let hosts = Hosts::default().carrier("none", Arc::new(|_, _| Err("no host".into())));
        let board = Board::new(&app, &scratch, Arc::new(hosts), Bounds::DECLARED).unwrap();
        let listener = TcpListener::bind(("127.0.0.1", 0)).unwrap();
        let addr = listener.local_addr().unwrap();
        let server = Arc::new(Server {
            state: Mutex::new(State {
                board,
                busy: false,
                ticks: 0,
            }),
            wake: Condvar::new(),
            hosts: Arc::new(AtomicUsize::new(0)),
            connections: Arc::new(AtomicUsize::new(0)),
            site_dir: open_site_root(&site).unwrap(),
            port: addr.port(),
            token: generate_session_token().unwrap(),
            io_timeout,
        });
        let accept_server = server.clone();
        std::thread::spawn(move || {
            for stream in listener.incoming().flatten() {
                accept_server.dispatch(stream);
            }
        });
        Fixture { dir, addr, server }
    }

    fn host(&self) -> String {
        format!("127.0.0.1:{}", self.addr.port())
    }

    fn origin(&self) -> String {
        format!("http://127.0.0.1:{}", self.addr.port())
    }

    fn token(&self) -> &str {
        &self.server.token
    }

    fn send(&self, raw: &[u8]) -> String {
        self.send_with_shutdown(raw, false)
    }

    fn send_with_shutdown(&self, raw: &[u8], shutdown_write: bool) -> String {
        let mut stream = TcpStream::connect(self.addr).unwrap();
        stream
            .set_read_timeout(Some(Duration::from_secs(2)))
            .unwrap();
        stream.write_all(raw).unwrap();
        if shutdown_write {
            let _ = stream.shutdown(Shutdown::Write);
        }
        let mut reply = Vec::new();
        stream.read_to_end(&mut reply).unwrap();
        String::from_utf8(reply).unwrap()
    }
}

impl Drop for Fixture {
    fn drop(&mut self) {
        let _ = &self.server;
        let _ = std::fs::remove_dir_all(&self.dir);
    }
}

#[test]
fn a_read_wakes_the_scheduler_when_a_card_waits() {
    let fixture = Fixture::new("read-wakes");
    let get = format!("GET /board HTTP/1.1\r\nHost: {}\r\n\r\n", fixture.host());
    let busy = || {
        assert!(fixture.send(get.as_bytes()).starts_with("HTTP/1.1 200"));
        fixture.server.state.lock().unwrap().busy
    };
    assert!(!busy());
    let card = json!([{
        "name": "card", "host": "none", "url": "/",
        "prefix": [], "fixture": [], "reads": []
    }]);
    let declare = Op::Declare(serde_json::from_value(card).unwrap());
    let mut state = fixture.server.state.lock().unwrap();
    state.board.call(declare).unwrap();
    drop(state);
    assert!(busy());
}

#[test]
fn confined_open_rejects_traversal_intermediate_symlinks_and_in_site_fifos() {
    let fixture = Fixture::new("traversal");
    let host = fixture.host();
    let outside = fixture.dir.join("outside.txt");
    let outside_dir = fixture.dir.join("outside_dir");
    std::fs::create_dir_all(&outside_dir).unwrap();
    std::fs::write(&outside, "secret").unwrap();
    std::fs::write(outside_dir.join("secret.txt"), "nested-secret").unwrap();

    #[cfg(unix)]
    {
        // FIFO outside site reached via traversal.
        let fifo = fixture.dir.join("trap.fifo");
        let status = std::process::Command::new("mkfifo")
            .arg(&fifo)
            .status()
            .unwrap();
        assert!(status.success());
        let req = format!(
            "GET /../../../../../../../..{} HTTP/1.1\r\nHost: {host}\r\n\r\n",
            fifo.display()
        );
        let reply = fixture.send(req.as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 404 Not Found\r\n"),
            "traversal to FIFO must return 404 immediately: {reply:?}"
        );

        // FIFO placed directly inside --site must never block on open.
        let site_fifo = fixture.dir.join("site/local.fifo");
        let status = std::process::Command::new("mkfifo")
            .arg(&site_fifo)
            .status()
            .unwrap();
        assert!(status.success());
        let reply =
            fixture.send(format!("GET /local.fifo HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 404 Not Found\r\n"),
            "FIFO inside site must return 404 immediately: {reply:?}"
        );

        // Leaf symlink escaping site.
        let escape = fixture.dir.join("site/escape.txt");
        std::os::unix::fs::symlink(&outside, &escape).unwrap();
        let reply =
            fixture.send(format!("GET /escape.txt HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 404 Not Found\r\n"),
            "leaf symlink must return 404: {reply:?}"
        );
        assert!(!reply.contains("secret"));

        // Intermediate directory symlink escaping site (O_DIRECTORY | O_NOFOLLOW).
        let link_dir = fixture.dir.join("site/assets");
        std::os::unix::fs::symlink(&outside_dir, &link_dir).unwrap();
        let reply = fixture
            .send(format!("GET /assets/secret.txt HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 404 Not Found\r\n"),
            "intermediate symlink dir must return 404: {reply:?}"
        );
        assert!(!reply.contains("nested-secret"));

        // Symlinked 404.html inside site must never leak outside content.
        std::fs::remove_file(fixture.dir.join("site/404.html")).unwrap();
        std::os::unix::fs::symlink(&outside, fixture.dir.join("site/404.html")).unwrap();
        let reply = fixture
            .send(format!("GET /does-not-exist HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
        assert!(reply.starts_with("HTTP/1.1 404 Not Found\r\n"), "{reply:?}");
        assert!(!reply.contains("secret"));
        assert!(!reply.contains(fixture.token()));
    }

    // Non-UTF-8 HTML file returns 404 instead of blank 200.
    std::fs::write(fixture.dir.join("site/bad.html"), [0xff, 0xfe, 0xfd]).unwrap();
    let bad_html =
        fixture.send(format!("GET /bad.html HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
    assert!(
        bad_html.starts_with("HTTP/1.1 404 Not Found\r\n"),
        "{bad_html:?}"
    );

    let req = format!(
        "GET /../../../../../../../..{} HTTP/1.1\r\nHost: {host}\r\n\r\n",
        outside.display()
    );
    let reply = fixture.send(req.as_bytes());
    assert!(reply.starts_with("HTTP/1.1 404 Not Found\r\n"), "{reply:?}");
    assert!(!reply.contains("secret"));

    let ok = fixture.send(format!("GET / HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
    assert!(ok.starts_with("HTTP/1.1 200 OK\r\n"), "{ok:?}");
    assert!(ok.contains("X-Frame-Options: DENY"));
    assert!(ok.contains("new Request(u,o)"));
    assert!(ok.contains("credentials:'omit'"));
    assert!(ok.contains(fixture.token()));
    assert!(ok.ends_with("<body>ok</body></html>"));
}

#[test]
fn host_origin_fetch_site_and_bearer_token_are_enforced() {
    let fixture = Fixture::new("auth");
    let host = fixture.host();
    let origin = fixture.origin();
    let token = fixture.token().to_string();

    // Missing or duplicate Host -> 400.
    assert!(fixture
        .send(b"GET / HTTP/1.1\r\n\r\n")
        .starts_with("HTTP/1.1 400 Bad Request\r\n"));
    assert!(fixture
        .send(format!("GET / HTTP/1.1\r\nHost: {host}\r\nHost: {host}\r\n\r\n").as_bytes())
        .starts_with("HTTP/1.1 400 Bad Request\r\n"));

    // DNS rebinding / wrong-port Host -> 403.
    for bad_host in [
        format!("evil.example:{}", fixture.addr.port()),
        "127.0.0.1:9999".into(),
        "127.0.0.1".into(),
    ] {
        let reply = fixture.send(format!("GET / HTTP/1.1\r\nHost: {bad_host}\r\n\r\n").as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 403 Forbidden\r\n"),
            "bad host `{bad_host}` must 403: {reply:?}"
        );
        assert!(!reply.contains(&token));
    }

    // Cross-origin / wrong-port / null Origin -> 403 even with valid token.
    for bad_origin in [
        "https://evil.example",
        "http://127.0.0.1:9999",
        "null",
        &format!("https://127.0.0.1:{}", fixture.addr.port()),
    ] {
        let req = format!(
            "POST /read HTTP/1.1\r\nHost: {host}\r\nOrigin: {bad_origin}\r\n\
             Authorization: Bearer {token}\r\n\r\n"
        );
        let reply = fixture.send(req.as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 403 Forbidden\r\n"),
            "bad origin `{bad_origin}` must 403: {reply:?}"
        );
    }

    // Cross-site and same-site (other port) Sec-Fetch-Site -> 403.
    for bad_site in ["cross-site", "same-site"] {
        let reply = fixture.send(
            format!("GET / HTTP/1.1\r\nHost: {host}\r\nSec-Fetch-Site: {bad_site}\r\n\r\n")
                .as_bytes(),
        );
        assert!(
            reply.starts_with("HTTP/1.1 403 Forbidden\r\n"),
            "Sec-Fetch-Site `{bad_site}` must 403: {reply:?}"
        );
        assert!(!reply.contains(&token));
    }

    // Unauthenticated POST or wrong/malformed bearer token -> 403.
    for req in [
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\n\r\n"),
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\nOrigin: {origin}\r\n\r\n"),
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer deadbeef\r\n\r\n"),
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Basic {token}\r\n\r\n"),
    ] {
        let reply = fixture.send(req.as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 403 Forbidden\r\n"),
            "unauthenticated POST must 403: {reply:?}"
        );
    }

    // Valid bearer token POST -> 200 (with or without matching same-origin Origin).
    let ok_bearer = fixture.send(
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer {token}\r\n\r\n")
            .as_bytes(),
    );
    assert!(
        ok_bearer.starts_with("HTTP/1.1 200 OK\r\n"),
        "{ok_bearer:?}"
    );

    let ok_browser = fixture.send(
        format!(
            "POST /read HTTP/1.1\r\nHost: {host}\r\nOrigin: {origin}\r\n\
             Sec-Fetch-Site: same-origin\r\nAuthorization: Bearer {token}\r\n\r\n"
        )
        .as_bytes(),
    );
    assert!(
        ok_browser.starts_with("HTTP/1.1 200 OK\r\n"),
        "{ok_browser:?}"
    );
}

#[test]
fn malformed_post_paths_and_truncated_headers_return_400() {
    let fixture = Fixture::new("post-paths");
    let host = fixture.host();
    let token = fixture.token().to_string();
    for target in ["?x", "é", "select"] {
        let request = format!(
            "POST {target} HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer {token}\r\n\r\n"
        );
        let reply = fixture.send(request.as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 400 Bad Request\r\n"),
            "expected 400 for malformed POST `{target}`, got {reply:?}"
        );
    }

    // Premature EOF without terminating blank line must never execute POST.
    for truncated in [
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer {token}"),
        format!("POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer {token}\r\n"),
    ] {
        let reply = fixture.send_with_shutdown(truncated.as_bytes(), true);
        assert!(
            reply.starts_with("HTTP/1.1 400 Bad Request\r\n"),
            "truncated header must return 400: {reply:?}"
        );
    }

    // Bare / repeated CR in header line -> 400.
    let bare_cr = format!("GET / HTTP/1.1\r\r\nHost: {host}\r\n\r\n");
    assert!(fixture
        .send(bare_cr.as_bytes())
        .starts_with("HTTP/1.1 400 Bad Request\r\n"));
}

#[test]
fn oversized_malformed_headers_and_connection_cap_are_enforced() {
    let fixture = Fixture::new("limits");
    let host = fixture.host();
    let token = fixture.token().to_string();

    // > 4 MiB body cap -> 413.
    for length in [
        (MAX_BODY_BYTES + 1).to_string(),
        "999999999999999".into(),
        "999999999999999999999999999".into(),
    ] {
        let req = format!(
            "POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer {token}\r\n\
             Content-Length: {length}\r\n\r\n"
        );
        let reply = fixture.send(req.as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 413 Payload Too Large\r\n"),
            "expected 413 for Content-Length {length}, got {reply:?}"
        );
    }

    // Strict Content-Length grammar (reject leading +, -, leading zero, duplicate, TE).
    for bad_hdr in [
        "Content-Length: +4",
        "Content-Length: -1",
        "Content-Length: 010",
        "Content-Length: 4\u{00a0}",
        "Content-Length: 0\r\nContent-Length: 0",
        "Transfer-Encoding: chunked",
    ] {
        let req = format!(
            "POST /read HTTP/1.1\r\nHost: {host}\r\nAuthorization: Bearer {token}\r\n\
             {bad_hdr}\r\n\r\n"
        );
        let reply = fixture.send(req.as_bytes());
        assert!(
            reply.starts_with("HTTP/1.1 400 Bad Request\r\n"),
            "expected 400 for `{bad_hdr}`, got {reply:?}"
        );
    }

    // > 16 KiB total headers -> 400.
    let big_headers = format!(
        "GET / HTTP/1.1\r\nHost: {host}\r\n{}\r\n",
        format!("X-Pad: {}\r\n", "a".repeat(1024)).repeat(17)
    );
    assert!(fixture
        .send(big_headers.as_bytes())
        .starts_with("HTTP/1.1 400 Bad Request\r\n"));

    // Header count flood -> 400.
    let many_headers = format!(
        "GET / HTTP/1.1\r\nHost: {host}\r\n{}\r\n",
        "X-Pad: v\r\n".repeat(MAX_HEADERS + 1)
    );
    let reply = fixture.send(many_headers.as_bytes());
    assert!(
        reply.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "expected 400 for header flood, got {reply:?}"
    );

    // Connection cap saturates cleanly via real ConnectionGuards with 503 and recovers on drop.
    let wait_until = Instant::now() + Duration::from_secs(2);
    while fixture.server.connections.load(Ordering::Acquire) != 0 {
        assert!(
            Instant::now() < wait_until,
            "prior worker did not release slot"
        );
        std::thread::sleep(Duration::from_millis(5));
    }
    let guards: Vec<_> = (0..MAX_CONNECTIONS)
        .map(|_| fixture.server.try_acquire_slot().expect("slot available"))
        .collect();
    let busy = fixture.send(format!("GET / HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
    assert!(
        busy.starts_with("HTTP/1.1 503 Service Unavailable\r\n"),
        "expected 503 at connection cap: {busy:?}"
    );
    drop(guards);

    let ok = fixture.send(format!("GET / HTTP/1.1\r\nHost: {host}\r\n\r\n").as_bytes());
    assert!(
        ok.starts_with("HTTP/1.1 200 OK\r\n"),
        "server must remain healthy after rejecting oversized requests: {ok:?}"
    );
}

#[test]
fn a_client_reads_the_refusal_of_a_request_that_was_not_read_to_its_end() {
    let fixture = Fixture::new("unread");
    let mut client = TcpStream::connect(fixture.addr).unwrap();
    client.write_all(b"GET / HTTP/1.1\r\nbad\r\n").unwrap();
    client.write_all(&[b'x'; 64 * 1024]).unwrap();
    // The first byte arrives before the server is done with the connection, the rest after.
    let mut reply = vec![0];
    client.read_exact(&mut reply).unwrap();
    let bound = Instant::now() + Duration::from_secs(30);
    while fixture.server.connections.load(Ordering::Acquire) != 0 {
        assert!(Instant::now() < bound, "the server kept the connection");
        std::thread::sleep(Duration::from_millis(5));
    }
    // Linux reports a reset after the end of the answer here and not from a read.
    assert!(client.take_error().unwrap().is_none());
    client.read_to_end(&mut reply).unwrap();
    let reply = String::from_utf8(reply).unwrap();
    assert!(
        reply.starts_with("HTTP/1.1 400 Bad Request\r\n"),
        "{reply:?}"
    );
    assert!(reply.ends_with("malformed header"), "{reply:?}");
}

#[test]
fn slow_trickle_header_hits_absolute_deadline_and_releases_slot() {
    let fixture = Fixture::with_timeout("trickle", Duration::from_millis(300));
    let start = Instant::now();
    let mut reader = TcpStream::connect(fixture.addr).unwrap();
    reader
        .set_read_timeout(Some(Duration::from_secs(2)))
        .unwrap();
    let mut writer = reader.try_clone().unwrap();
    // Keep dribbling one byte every 50 ms for up to 3 s (far past the 900 ms ceiling),
    // while reading concurrently so an inactivity-only timeout cannot pass this test.
    let trickle = std::thread::spawn(move || {
        for _ in 0..60 {
            if writer.write_all(b"G").is_err() {
                break;
            }
            std::thread::sleep(Duration::from_millis(50));
        }
    });
    let mut reply = Vec::new();
    let _ = reader.read_to_end(&mut reply);
    let elapsed = start.elapsed();
    let reply = String::from_utf8(reply).unwrap();
    assert!(
        reply.starts_with("HTTP/1.1 408 Request Timeout\r\n"),
        "trickling header must return 408 while bytes continue arriving: {reply:?}"
    );
    assert!(
        elapsed < Duration::from_millis(900),
        "trickling header elapsed {elapsed:?}, exceeding absolute deadline window"
    );
    let wait_until = Instant::now() + Duration::from_secs(1);
    while fixture.server.connections.load(Ordering::Acquire) != 0 {
        assert!(
            Instant::now() < wait_until,
            "timed-out worker did not release slot"
        );
        std::thread::sleep(Duration::from_millis(5));
    }
    drop(reader);
    let _ = trickle.join();
}
