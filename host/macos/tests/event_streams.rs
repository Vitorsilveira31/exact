//! The reader of declared event streams (LLP 1016.000 D9).
use exact_macos::{
    build::{emit_links, preview_recipe_args},
    MacosAppConfig,
};

const STREAMS: &str = "event record opened closed 60000 0";

#[test]
fn only_a_declared_stream_links_the_reader() {
    let plan = contract::compile("component App:\n  view:\n    text \"Hi\"\n").unwrap();
    let config = MacosAppConfig::defaults_for("Live");
    for release in [true, false] {
        let (mut product, _) = preview_recipe_args(&plan, &config, release).unwrap();
        for rows in ["", STREAMS] {
            product.archive_plan.event_streams = rows.into();
            let recipe = exact_apple_tool::build::core_archive_recipe(
                "out",
                &product.archive_plan,
                Some("links.rs"),
            );
            let args = recipe.unwrap().join(" ");
            let (header, swift) = emit_links(&product);
            let reads = !rows.is_empty();
            assert_eq!(args.contains("exact_event_streams"), reads);
            assert_eq!(args.contains(STREAMS), reads);
            assert_eq!(args.contains("event-streams"), reads);
            assert_eq!(header.contains("_stream_input("), reads);
            assert_eq!(swift.contains("let takeEventStreams = "), reads);
            assert_eq!(
                swift.contains("func drainEventStreams(_: SessionView) {}"),
                !reads
            );
        }
    }
}

#[cfg(target_os = "macos")]
mod reader {
    use std::io::{BufRead, BufReader, Read, Write};
    use std::net::{TcpListener, TcpStream};
    use std::path::Path;
    use std::process::Command;
    use std::sync::mpsc::{channel, Sender};
    use std::time::{Duration, Instant};

    /// The path, its token, and how long the client stayed after the answer.
    type Visit = (String, String, Duration);

    fn answer(mut stream: TcpStream, visits: &Sender<Visit>) {
        let mut head = BufReader::new(stream.try_clone().unwrap());
        let mut lines = Vec::new();
        loop {
            let mut line = String::new();
            head.read_line(&mut line).unwrap();
            if line.trim().is_empty() {
                break;
            }
            lines.push(line.trim().to_owned());
        }
        let path = lines[0].split(' ').nth(1).unwrap().to_owned();
        assert!(
            lines.iter().any(|l| l == "Accept: text/event-stream"),
            "{lines:?}"
        );
        let token = (lines.iter().find_map(|l| l.strip_prefix("X-Token: ")))
            .unwrap()
            .to_owned();
        let started = Instant::now();
        let status = if path == "/moved" {
            "302 Found\r\nLocation: /two"
        } else {
            "200 OK"
        };
        let _ = write!(
            stream,
            "HTTP/1.1 {status}\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n"
        );
        let mut events = String::new();
        match path.as_str() {
            "/stalled" => events += "data: 1\n\n",
            "/two" | "/held" | "/late" => events += "data: 1\n\ndata: 2\n\n",
            "/flood" => events.extend((0..20_000).map(|i| format!("data: {i}\n\n"))),
            _ => {}
        }
        let _ = stream.write_all(events.as_bytes());
        if path == "/beat" {
            for _ in 0..5 {
                std::thread::sleep(Duration::from_millis(300));
                let _ = stream.write_all(b":\n");
            }
        }
        if !matches!(path.as_str(), "/two" | "/held" | "/late" | "/stalled") {
            return;
        }
        // The client closes a connection that it no longer reads.
        stream
            .set_read_timeout(Some(Duration::from_secs(5)))
            .unwrap();
        let _ = stream.read(&mut [0]);
        visits.send((path, token, started.elapsed())).unwrap();
    }

    /// Run the reader against a loopback server, with `change` made to its source.
    fn read(change: (&str, &str)) -> (String, Vec<Visit>) {
        run(change, false)
    }

    fn run(change: (&str, &str), account: bool) -> (String, Vec<Visit>) {
        let root = Path::new(env!("CARGO_MANIFEST_DIR"));
        let dir = tempfile::tempdir().unwrap();
        let source = root.join("../../apple/streams/EventStreams.swift");
        let source = std::fs::read_to_string(source).unwrap();
        assert!(source.contains(change.0));
        let reader = dir.path().join("EventStreams.swift");
        std::fs::write(&reader, source.replace(change.0, change.1)).unwrap();
        let main = dir.path().join("main.swift");
        let program = if account {
            include_str!("AccountStreams.swift")
        } else {
            include_str!("EventStreams.swift")
        };
        std::fs::write(&main, program).unwrap();
        let binary = dir.path().join("reader");
        let mut compiler = Command::new("xcrun");
        compiler.args(["swiftc", "-swift-version", "5", "-suppress-warnings"]);
        if account {
            compiler
                .arg("-DACCOUNT_STREAMS")
                .arg(root.join("../../apple/streams/AccountStream.swift"));
        } else {
            let stub = dir.path().join("Stub.swift");
            let (mut header, mut links) = Default::default();
            exact_apple_tool::build::streams::register("", super::STREAMS, &mut header, &mut links);
            let stub_line = links.lines().find(|line| line.contains("func webSocket"));
            std::fs::write(&stub, stub_line.unwrap()).unwrap();
            compiler.arg(stub);
        }
        let status = compiler
            .args([&reader, &main])
            .arg(root.join("tests/StreamHost.swift"))
            .arg("-o")
            .arg(&binary)
            .status()
            .unwrap();
        assert!(status.success());
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let origin = format!("http://{}", listener.local_addr().unwrap());
        let (visits, seen) = channel();
        std::thread::spawn(move || {
            for stream in listener.incoming().flatten() {
                let visits = visits.clone();
                std::thread::spawn(move || answer(stream, &visits));
            }
        });
        let file = dir.path().join("events");
        std::fs::write(&file, "data: 1\n\n").unwrap();
        let output = Command::new(binary)
            .arg(if account {
                format!("{origin}/two")
            } else {
                origin
            })
            .arg(format!("file://{}", file.display()))
            .output()
            .unwrap();
        assert!(output.status.success(), "{output:?}");
        if account {
            let visit = seen.recv_timeout(Duration::from_secs(5)).unwrap();
            return (String::from_utf8(output.stdout).unwrap(), vec![visit]);
        }
        std::thread::sleep(Duration::from_millis(300));
        (
            String::from_utf8(output.stdout).unwrap(),
            seen.try_iter().collect(),
        )
    }

    #[test]
    fn account_reader_never_reenters_the_door_and_retries_after_contention() {
        let (text, visits) = run(("", ""), true);
        assert_eq!(visits[0].1, "t-account");
        assert_eq!(
            text,
            "unsupported 0 reentered false\n[\"failed\"]\n[\"failed\"]\n[\"failed\"]\nretry 2 18\n"
        );
    }

    const READ: &str = "\
1 open 200, idle 0 18
2 open 200, closed 0 10
3 open 302, closed 0 0
4 open 200, closed 0 248890
5 open 200 18
6 open 200, idle 0 18
7 open 200, idle 0 9
8 failed The address is not an HTTP URL 0
two [\"data: 1\", \"data: 2\"]
in order true
largest 1024
";

    #[test]
    fn the_reader_passes_on_every_byte_and_ends_a_silent_stream_once() {
        let (text, visits) = read(("", ""));
        assert_eq!(text, READ);
        let stayed = |path| visits.iter().find(|v| v.0 == path).expect("a visit");
        assert_eq!(stayed("/two").1, "t-two");
        assert!(stayed("/two").2 >= Duration::from_millis(550));
        assert!(stayed("/held").2 < Duration::from_millis(500));
        // The reader follows no redirect.
        assert_eq!(visits.iter().filter(|v| v.0 == "/two").count(), 1);
        for (seed, change) in [
            (
                "the rest of a read is dropped",
                ("unread.removeFirst(piece.count)", "unread = Data()"),
            ),
            (
                "bytes do not renew the deadline",
                ("(reading, heard) = (false, .now)", "reading = false"),
            ),
            (
                "the timer does not start again after a long turn",
                ("if !watching { watch() }", ""),
            ),
        ] {
            assert_ne!(read(change).0, READ, "{seed}");
        }
        // Without the check of the address, the answer still ends the stream.
        let (text, _) = read((r#"["https", "http"]"#, r#"["file", "http"]"#));
        assert!(
            text.contains("8 failed The answer is not HTTP 0\n"),
            "{text}"
        );
    }
}
