//! Printing the envelope: a reader that has gone away is not a failure of
//! the command, but any other failure to print is an environment error with
//! its record on stderr.

use std::io::{self, Write};

struct Failing(io::ErrorKind);

impl Write for Failing {
    fn write(&mut self, _: &[u8]) -> io::Result<usize> {
        Err(io::Error::from(self.0))
    }
    fn flush(&mut self) -> io::Result<()> {
        Ok(())
    }
}

fn version() -> exact_op::Envelope {
    exact_cli::run(&["version".to_string()], std::path::Path::new("."))
}

#[test]
fn a_full_disk_is_an_environment_error_on_stderr() {
    for json in [false, true] {
        let mut err = Vec::new();
        let code = exact_cli::emit(
            &version(),
            json,
            &mut Failing(io::ErrorKind::StorageFull),
            &mut err,
        );
        let err = String::from_utf8(err).unwrap();
        assert_eq!(code, 3, "{err}");
        assert!(err.contains("cli.output-failed"), "{err}");
    }
}

#[test]
fn a_closed_pipe_keeps_the_verdict() {
    let mut err = Vec::new();
    let code = exact_cli::emit(
        &version(),
        false,
        &mut Failing(io::ErrorKind::BrokenPipe),
        &mut err,
    );
    assert_eq!((code, err.len()), (0, 0));
}

#[test]
fn a_printed_envelope_keeps_its_code() {
    let (mut out, mut err) = (Vec::new(), Vec::new());
    assert_eq!(exact_cli::emit(&version(), true, &mut out, &mut err), 0);
    let printed: serde_json::Value = serde_json::from_slice(&out).unwrap();
    assert_eq!(printed["verdict"], "pass");
}

#[test]
fn every_finding_prints_its_code_before_its_message() {
    let fixtures = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../diag/fixtures");
    for (fixture, code) in [
        ("lower-termination-bound", "lower-termination-bound"),
        ("check.finding", "lower-unknown-attr"),
        ("analyze-read-after-assign", "analyze-read-after-assign"),
    ] {
        let checked = exact_cli::run(
            &["check".to_string()],
            &fixtures.join(fixture).join("input"),
        );
        let printed: Vec<_> = checked.findings.iter().map(exact_diag::render).collect();
        let line = format!("\n  [{code}] ");
        assert!(
            printed.iter().any(|text| text.contains(&line)),
            "{printed:?}"
        );
        assert!(
            printed.iter().all(|text| text.contains("\n  [")),
            "{printed:?}"
        );
    }
}

#[test]
fn a_check_for_a_host_says_when_errors_kept_it_from_asking_the_host() {
    let app = std::env::temp_dir().join(format!("exact-unasked-{}", std::process::id()));
    std::fs::create_dir_all(&app).unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"name":"A","app":{"id":"com.example.a","name":"A"}}"#,
    )
    .unwrap();
    let check = |attribute: &str| {
        let source = format!(
            "component App:\n  view:\n    column:\n      iframe src=\"https://a.example/\" partition=\"persist:a\"\n      text \"A\"{attribute}\n"
        );
        std::fs::write(app.join("app.contract"), source).unwrap();
        let args = ["check", "web", "app.contract"].map(str::to_string);
        exact_cli::run(&args, &app)
    };
    let (blocked, asked) = (check(" colour=\"red\""), check(""));
    std::fs::remove_dir_all(&app).unwrap();
    let note = "Fix these errors to see what web refuses.";
    assert_eq!(blocked.findings.len(), 1, "{:?}", blocked.findings);
    assert!(blocked.text.contains(note), "{}", blocked.text);
    assert_eq!(asked.findings.len(), 1, "{:?}", asked.findings);
    assert!(
        asked.findings[0].message.contains("partition"),
        "{:?}",
        asked.findings
    );
    assert!(!asked.text.contains(note), "{}", asked.text);
}
