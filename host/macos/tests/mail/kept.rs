//! What a sign-out with `reset` leaves of the kept answers on disk, by the window that signs out.
use super::*;
use std::io::{BufRead, BufReader, Write};
use std::net::TcpListener;

#[test]
#[ignore = "signs out in AppKit windows with the engine on the worker"]
fn a_reset_in_any_window_deletes_kept_answers_on_worker() {
    exercise(true);
}

#[test]
#[ignore = "signs out in AppKit windows with the engine on the main thread"]
fn a_reset_in_any_window_deletes_kept_answers_on_main() {
    exercise(false);
}

fn exercise(worker: bool) {
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let address = listener.local_addr().unwrap().to_string();
    std::thread::spawn(move || {
        let mut papers = 0;
        for stream in listener.incoming() {
            let mut stream = stream.unwrap();
            let mut lines = BufReader::new(&stream).lines().map_while(Result::ok);
            let Some(request) = lines.next() else {
                continue;
            };
            lines.find(|line| line.is_empty());
            let title = if request.starts_with("GET /mail ") {
                "Ann's letter".to_owned()
            } else {
                papers += 1;
                format!("news {papers}")
            };
            let body = serde_json::json!({ "title": title }).to_string();
            let length = body.len();
            let _ = write!(
                stream,
                "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: {length}\r\nConnection: close\r\n\r\n{body}",
            );
        }
    });
    let app = tempfile::tempdir().unwrap();
    let source = include_str!("kept.contract").replace("127.0.0.1:8787", &address);
    fs::write(app.path().join("app.contract"), source).unwrap();
    let config = serde_json::json!({
        "app": {"name": "KeptAnswers", "id": "org.example.keptanswers"},
        "host": {"macos": {"workerEngine": worker}}
    });
    fs::write(app.path().join("app.json"), config.to_string()).unwrap();
    let out = workspace_root().join(format!("target/macos-kept-{worker}"));
    let fixture = include_str!("KeptAnswersWindow.swift");
    let mut results = Vec::new();
    for case in ["only", "second", "last"] {
        let home = build_window_fixture(
            app.path(),
            &out,
            "KeptAnswers",
            &format!("private let expectsWorker = {worker}\n{fixture}"),
            WindowMode::Offscreen,
        );
        fs::write(home.path().join("case"), case).unwrap();
        run_window(&home, "KeptAnswers", Some("--exact-background"));
        let result = fs::read_to_string(home.path().join("result")).unwrap();
        results.push(format!("{case}: {result}"));
    }
    assert_eq!(
        results,
        [
            "only: deleted",
            "second: deleted, stays away",
            "last: deleted"
        ]
    );
}
