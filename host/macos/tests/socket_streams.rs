//! The connections of declared WebSocket streams (LLP 1016.000 D13).
use exact_macos::{
    build::{emit_links, preview_recipe_args},
    MacosAppConfig,
};

#[test]
fn only_a_websocket_source_links_the_socket() {
    let plan = contract::compile("component App:\n  view:\n    text \"Hi\"\n").unwrap();
    let config = MacosAppConfig::defaults_for("Live");
    let (mut product, _) = preview_recipe_args(&plan, &config, true).unwrap();
    let events = "event record opened closed 60000 0";
    let both = format!("{events}\nlast record - - 60000 1 socket");
    for (rows, opens) in [("", false), (events, false), (&both, true)] {
        product.archive_plan.event_streams = rows.into();
        let recipe = exact_apple_tool::build::core_archive_recipe(
            "out",
            &product.archive_plan,
            Some("links.rs"),
        );
        assert_eq!(
            recipe.unwrap().join(" ").contains("exact_socket_streams"),
            opens
        );
        let (_, swift) = emit_links(&product);
        let stub = swift.contains("func webSocket(_: EventStreams");
        assert_eq!(stub, !rows.is_empty() && !opens);
    }
}

#[cfg(target_os = "macos")]
#[path = "../../../apple/tool/tests/support/socket.rs"]
mod socket;

#[cfg(target_os = "macos")]
mod reader {
    use super::socket::*;
    use std::net::{TcpListener, TcpStream};
    use std::path::Path;
    use std::process::Command;
    use std::sync::mpsc::{channel, Sender};

    /// Play the part that the path names, then report the close code that the client sends, or 0
    /// if it only drops the connection. The system does that to a process of low priority.
    fn answer(mut stream: TcpStream, closes: &Sender<(String, u16)>) -> std::io::Result<()> {
        let request = Request::read(&mut stream)?;
        let path = request.path.trim_start_matches('/').to_owned();
        assert_eq!(request.header("Authorization"), Some("Bearer t"));
        if path == "moved" {
            closes.send((path, 302)).unwrap();
            let moved = "HTTP/1.1 302 Found\r\nLocation: /feed\r\nContent-Length: 0\r\n\r\n";
            return std::io::Write::write_all(&mut stream, moved.as_bytes());
        }
        let extra = match path.as_str() {
            "protocol" => "Sec-WebSocket-Protocol: prices\r\n",
            _ => "",
        };
        request.accept(&mut stream, extra)?;
        let long = "x".repeat(65_537);
        let messages: &[(u8, &str)] = match path.as_str() {
            "exact" => &[(TEXT, &long[1..])],
            "over" => &[(TEXT, &long)],
            "binary" => &[(2, "b")],
            "ended" => &[(TEXT, "1"), (TEXT, "2"), (CLOSE, "")],
            "stalled" => &[(TEXT, "1")],
            "slow" => &[(TEXT, "1"), (TEXT, "2"), (TEXT, "3"), (CLOSE, "")],
            "slow-dropped" => &[(TEXT, "1"), (TEXT, "2"), (TEXT, "3")],
            "retired" | "dropped" => &[(TEXT, "1"), (TEXT, "2")],
            _ => &[],
        };
        for (kind, body) in messages {
            let body = if *kind == CLOSE {
                &[3, 232][..]
            } else {
                body.as_bytes()
            };
            send(&mut stream, *kind, body)?;
        }
        if path == "slow" || path.ends_with("dropped") {
            return Ok(());
        }
        loop {
            let (kind, body) = receive(&mut stream).unwrap_or((CLOSE, vec![0, 0]));
            match kind {
                TEXT if path == "feed" => {
                    assert_eq!(body, b"subscribe");
                    send(&mut stream, TEXT, b"10")?;
                    send(&mut stream, TEXT, b"11")?;
                }
                PING if !matches!(path.as_str(), "mute" | "stalled") => {
                    send(&mut stream, PONG, &body)?
                }
                CLOSE => {
                    let code = u16::from_be_bytes([body[0], body[1]]);
                    closes.send((path, code)).unwrap();
                    return Ok(());
                }
                _ => {}
            }
        }
    }

    /// Follow `paths` on a loopback server for four idle times, with `change` made to the source.
    fn read(paths: &str, change: (&str, &str)) -> (String, Vec<(String, u16)>) {
        let root = Path::new(env!("CARGO_MANIFEST_DIR"));
        let dir = tempfile::tempdir().unwrap();
        let sources = root.join("../../apple/streams");
        let source = std::fs::read_to_string(sources.join("SocketStream.swift")).unwrap();
        assert!(source.contains(change.0));
        let reader = dir.path().join("SocketStream.swift");
        std::fs::write(&reader, source.replace(change.0, change.1)).unwrap();
        let main = dir.path().join("main.swift");
        std::fs::write(&main, include_str!("SocketStreams.swift")).unwrap();
        let binary = dir.path().join("reader");
        let status = Command::new("xcrun")
            .args(["swiftc", "-swift-version", "5", "-suppress-warnings"])
            .args([&reader, &main, &sources.join("EventStreams.swift")])
            .arg(root.join("tests/StreamHost.swift"))
            .arg("-o")
            .arg(&binary)
            .status()
            .unwrap();
        assert!(status.success());
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let origin = format!("ws://{}", listener.local_addr().unwrap());
        let (closes, seen) = channel();
        std::thread::spawn(move || {
            for stream in listener.incoming().flatten() {
                let closes = closes.clone();
                std::thread::spawn(move || answer(stream, &closes));
            }
        });
        let output = Command::new(binary)
            .args([&origin, paths])
            .output()
            .unwrap();
        assert!(output.status.success(), "{output:?}");
        std::thread::sleep(std::time::Duration::from_millis(200));
        let text = String::from_utf8(output.stdout).unwrap();
        (text, seen.try_iter().collect())
    }

    #[test]
    fn a_socket_passes_on_each_message_and_ends_once() {
        let paths = "feed,ended,dropped,exact,over,binary,moved,protocol,other-protocol,retired";
        let (text, closes) = read(paths, ("", ""));
        let heard = |path: &str| {
            let mut lines = text.lines().filter_map(|line| line.split_once(": "));
            lines.find(|line| line.0 == path).expect(path).1.to_owned()
        };
        assert_eq!(heard("feed"), "open 101, sent 1, message 10, message 11");
        assert_eq!(heard("ended"), "open 101, message 1, message 2, closed 0");
        let dropped = heard("dropped");
        assert!(dropped.starts_with("open 101, message 1, message 2, failed "));
        assert_eq!(
            heard("exact"),
            format!("open 101, message {}", "x".repeat(60))
        );
        assert_eq!(heard("over"), "open 101, refused Event exceeds 64 KiB");
        assert_eq!(
            heard("binary"),
            "open 101, refused Binary WebSocket message"
        );
        assert!(heard("moved").starts_with("failed "));
        assert_eq!(heard("protocol"), "open 101");
        assert!(heard("other-protocol").starts_with("failed "));
        // The app withdrew its request with the first message.
        assert_eq!(heard("retired"), "open 101, message 1");
        let mut left = closes.iter().filter(|close| close.0 == "feed");
        assert!(matches!(left.next(), Some((_, 0 | 1000))), "{closes:?}");

        // Seed a reader that asks for the buffered message instead of retiring.
        let stop = "owner = nil\n    task?.cancel(with: .normalClosure, reason: nil)";
        let (text, _) = read("retired", (stop, "read()"));
        assert!(text.contains("message 2"), "{text}");
    }

    /// What the engine heard on `path`, without the reports of its own sends. The server has
    /// closed when the first answer leaves, so that send fails.
    fn heard_in_slow_turns(path: &str, change: (&str, &str)) -> String {
        let (text, _) = read(path, change);
        let (_, heard) = text.trim_end().split_once(": ").unwrap();
        let heard = heard.split(", ").filter(|input| !input.starts_with("sent"));
        heard.collect::<Vec<_>>().join(", ")
    }

    #[test]
    fn messages_that_arrived_before_a_close_run_first_when_turns_are_slow() {
        let all = "open 101, message 1, message 2, message 3, closed 0";
        assert_eq!(heard_in_slow_turns("slow", ("", "")), all);
        let dropped = heard_in_slow_turns("slow-dropped", ("", ""));
        let messages = "open 101, message 1, message 2, message 3, failed ";
        assert!(dropped.starts_with(messages), "{dropped}");
        assert_eq!(dropped.matches("failed").count(), 1);
        for (seed, change) in [
            (
                "the next messages stay in the task",
                (
                    "receives + unread.count < 16",
                    "receives + unread.count < 1",
                ),
            ),
            (
                "the end does not wait",
                (
                    "    guard !reading else { return }\n    if !unread",
                    "    if ended == nil, reading { return }\n    if ended == nil, !unread",
                ),
            ),
        ] {
            assert_ne!(heard_in_slow_turns("slow", change), all, "{seed}");
        }
    }

    #[test]
    fn the_timer_rests_during_a_turn_and_starts_again() {
        let all = "stalled: open 101, message 1, idle 0\n";
        let count = "watching = owner != nil && !reading";
        let counted = format!("{count}; print(\"tick\")");
        let (text, _) = read("stalled", (count, &counted));
        let (ticks, rest): (Vec<_>, Vec<_>) = text.lines().partition(|line| *line == "tick");
        assert_eq!(rest.join("\n") + "\n", all);
        assert!(ticks.len() < 10, "{} ticks", ticks.len());
        let (text, _) = read("stalled", ("if !watching { watch() }", ""));
        assert_ne!(text, all);
    }

    #[test]
    fn a_server_that_answers_pings_keeps_a_quiet_socket_open() {
        let (text, _) = read("quiet,mute", ("", ""));
        assert_eq!(text, "quiet: open 101\nmute: open 101, idle 0\n");
        for change in [
            ("if error == nil { self?.heard = .now }", ""),
            ("{ ping() }", "{}"),
        ] {
            let (text, _) = read("quiet", change);
            assert_eq!(text, "quiet: open 101, idle 0\n", "{change:?}");
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn an_actor_waits_for_the_peers_close_frame() {
    use socket::*;
    use std::{net::TcpListener, process::Command};

    let dir = tempfile::tempdir().unwrap();
    let binary = dir.path().join("actor");
    assert!(Command::new("xcrun")
        .args([
            "swiftc",
            "-swift-version",
            "6",
            "../../apple/streams/ActorSocket.swift",
            "tests/ActorSocketTest.swift",
            "-o"
        ])
        .arg(&binary)
        .status()
        .unwrap()
        .success());
    let run = |path: &'static str| {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let url = format!("ws://{}/{path}", listener.local_addr().unwrap());
        let server = std::thread::spawn(move || {
            let mut peer = listener.accept().unwrap().0;
            let request = Request::read(&mut peer).unwrap();
            assert_eq!(request.path, format!("/{path}"));
            request
                .accept(&mut peer, "Sec-WebSocket-Protocol: v2\r\n")
                .unwrap();
            if path == "reply" {
                send(&mut peer, TEXT, &vec![b'x'; 1 << 20]).unwrap();
                send(&mut peer, 2, &vec![255; 1 << 20]).unwrap();
            } else if path == "reset" {
                // Fill every receive before the worker closes and frees its handle.
                for _ in 0..8 {
                    send(&mut peer, TEXT, b"x").unwrap();
                }
            } else if path == "remote" {
                send(&mut peer, CLOSE, b"\x0b\xb8remote").unwrap();
            }
            let (kind, data) = receive(&mut peer).unwrap();
            assert_eq!(kind, CLOSE);
            if path == "reply" {
                assert_eq!(data, b"\x0b\xb9bye");
                send(&mut peer, CLOSE, b"\x13\x87end").unwrap();
            } else if path == "remote" {
                assert_eq!(data, b"\x0b\xb8remote");
            } else {
                assert_eq!(data, 1000u16.to_be_bytes());
                if path == "reset" {
                    send(&mut peer, CLOSE, &data).unwrap();
                }
            }
        });
        let output = Command::new(&binary).arg(url).output().unwrap();
        assert!(output.status.success(), "{output:?}");
        server.join().unwrap();
        String::from_utf8(output.stdout).unwrap()
    };
    assert_eq!(run("drop"), "open v2\nfailed\nreleased\n");
    assert_eq!(
        run("reply"),
        "open v2\nmessage 1 1048576 120\nmessage 2 1048576 255\nclose 4999 end\nreleased\n"
    );
    assert_eq!(run("remote"), "open v2\nclose 3000 remote\nreleased\n");
    let full = "message 1 1 120\n".repeat(8);
    assert_eq!(
        run("reset"),
        format!("open v2\n{full}close 1000 \nreleased\n")
    );
}
