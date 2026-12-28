//! The binary: its exit status agrees with the envelope's verdict for every
//! verb, `--json` prints one envelope on stdout, and a refusal for a
//! terminal goes to stderr (LLP 1172.010 E6).

#[path = "support/android.rs"]
mod android;
#[path = "process/android_host_pack.rs"]
mod android_host_pack;
#[path = "process/android_setup.rs"]
mod android_setup;
#[path = "process/android_updates.rs"]
mod android_updates;
#[cfg(unix)]
#[path = "process/app_folder.rs"]
mod app_folder;
#[cfg(unix)]
#[path = "process/element_actions.rs"]
mod element_actions;
#[cfg(all(target_os = "linux", target_arch = "x86_64"))]
#[path = "process/linux.rs"]
mod linux;
#[cfg(target_os = "macos")]
#[path = "process/macos_stopped.rs"]
mod macos_stopped;
#[path = "process/stdin.rs"]
mod stdin;
#[path = "process/test_server.rs"]
mod test_server;
#[path = "process/web_check.rs"]
mod web_check;
#[path = "process/windows.rs"]
mod windows;

use android_setup::assert_android_blocked;
#[cfg(unix)]
use android_setup::direct_build_warnings;
use std::process::Command;

#[test]
#[cfg(all(debug_assertions, unix))]
fn the_process_cli_does_not_link_module_startup() {
    let mut nm = if cfg!(target_os = "macos") {
        let mut command = Command::new("xcrun");
        command.arg("llvm-nm");
        command
    } else {
        Command::new("nm")
    };
    let symbols = nm
        .args(["--demangle", "--defined-only", env!("CARGO_BIN_EXE_exact")])
        .output()
        .unwrap();
    assert!(symbols.status.success(), "{:?}", symbols.stderr);
    let symbols = String::from_utf8_lossy(&symbols.stdout);
    for starter in [
        "exact_session::startup::process",
        "exact_session::origin::start",
    ] {
        assert!(
            symbols.contains(starter),
            "missing startup symbol: {starter}"
        );
    }
    let linked: Vec<_> = symbols
        .lines()
        .filter(|symbol| is_module_startup(symbol))
        .collect();
    assert!(linked.is_empty(), "module startup symbols: {linked:?}");
}

#[cfg(all(debug_assertions, unix))]
fn is_module_startup(symbol: &str) -> bool {
    symbol.contains("exact_session::carried::module_carrier")
        || symbol
            .split_once("exact_session::carried::AppCarriers")
            .is_some_and(|(_, suffix)| {
                let method = suffix.strip_prefix('>').unwrap_or(suffix);
                method.starts_with("::with_module")
                    || method.starts_with("::with_collection_module")
            })
}

#[test]
#[cfg(all(debug_assertions, unix))]
fn the_link_check_detects_module_startup_and_its_closures() {
    for starter in [
        "exact_session::carried::module_carrier",
        "<exact_session::carried::AppCarriers>::with_module",
        "<exact_session::carried::AppCarriers>::with_collection_module",
        "exact_session::carried::AppCarriers::with_module",
        "exact_session::carried::AppCarriers::with_collection_module",
    ] {
        assert!(is_module_startup(starter), "{starter}");
        assert!(is_module_startup(&format!("{starter}::{{closure}}")));
        assert!(is_module_startup(&format!("{starter}::<Fixture>")));
    }
    assert!(!is_module_startup(
        "<exact_session::carried::AppCarriers>::with_builder"
    ));
    assert!(!is_module_startup("exact_session::origin::start"));
}

fn exact(args: &[&str]) -> (i32, String, String) {
    let out = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(args)
        .current_dir(env!("CARGO_TARGET_TMPDIR"))
        .output()
        .unwrap();
    let text = |b: Vec<u8>| String::from_utf8(b).unwrap();
    (
        out.status.code().expect("exited, not killed"),
        text(out.stdout),
        text(out.stderr),
    )
}

#[test]
fn exit_status_agrees_with_the_verdict_for_every_verb() {
    let cases: &[(&[&str], i32, &str)] = &[
        (&["help"], 0, "pass"),
        (&["version"], 0, "pass"),
        (&["ops", "fix"], 0, "pass"),
        (&["explain", "cli.internal"], 0, "pass"),
        (&["fix", "no-such-records.json"], 2, "usage"),
        (&["explain", "nothing.here"], 2, "usage"),
        (&["version", "web"], 2, "usage"),
        (&["help", "deploy"], 2, "usage"),
        (&["ops", "--nope"], 2, "usage"),
        (&[], 2, "usage"),
        (&["fix", "--help"], 0, "pass"),
        (&["version", "ios", "--help"], 2, "usage"),
        (&["version", "extra", "--help"], 2, "usage"),
        (&["--help", "--bogus"], 2, "usage"),
        (&["-h", "extra"], 2, "usage"),
    ];
    for &(args, code, verdict) in cases {
        let mut with_json = args.to_vec();
        with_json.push("--json");
        let (status, stdout, _) = exact(&with_json);
        let envelope: serde_json::Value = serde_json::from_str(&stdout).unwrap();
        assert_eq!(
            (status, envelope["verdict"].as_str().unwrap()),
            (code, verdict),
            "exact {args:?}"
        );
        assert_eq!(envelope["exit_code"], code);
    }
}

#[test]
fn a_terminal_gets_results_on_stdout_and_refusals_on_stderr() {
    let (status, stdout, stderr) = exact(&["version"]);
    assert_eq!(status, 0);
    assert!(
        stdout.starts_with("exact 0.") && stderr.is_empty(),
        "{stdout}"
    );

    let (status, stdout, stderr) = exact(&["verison"]);
    assert_eq!(status, 2);
    assert!(stdout.is_empty());
    assert!(
        stderr.contains("error[cli.unknown-verb]") && stderr.contains("usage (exit 2)"),
        "{stderr}"
    );
}

#[test]
#[cfg(unix)]
fn an_argument_that_is_not_unicode_is_refused_in_an_envelope() {
    use std::os::unix::ffi::OsStrExt;
    let out = Command::new(env!("CARGO_BIN_EXE_exact"))
        .arg("explain")
        .arg(std::ffi::OsStr::from_bytes(b"cli.\xffid"))
        .arg("--json")
        .current_dir(env!("CARGO_TARGET_TMPDIR"))
        .output()
        .unwrap();
    let stdout = String::from_utf8(out.stdout).unwrap();
    let envelope: serde_json::Value = serde_json::from_str(&stdout)
        .unwrap_or_else(|e| panic!("{e}: {stdout}{}", String::from_utf8_lossy(&out.stderr)));
    assert_eq!(out.status.code(), Some(2));
    assert_eq!(envelope["findings"][0]["id"], "cli.argument-encoding");
    assert_eq!(envelope["receipt"]["argv"][2], "cli.\u{fffd}id");
}

#[test]
fn exact_check_json_piped_into_exact_fix_stdin_repairs_in_one_shot() {
    use std::io::Write;
    use std::process::Stdio;

    let dir = std::path::Path::new(env!("CARGO_TARGET_TMPDIR"))
        .join(format!("exact_check_fix_pipe_{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    std::fs::create_dir_all(&dir).unwrap();

    std::fs::write(
        dir.join("parts.contract"),
        "component Badge(label: string):\n  view:\n    text(label)\n",
    )
    .unwrap();
    std::fs::write(
        dir.join("app.contract"),
        "component App:\n  state n: number = 0\n  action inc:\n    n = n + 1\n  view:\n    row(alignItems=\"center\"):\n      hstack:\n        Badge(label=\"ok\")\n      button(\"Go\", onClick=inc)\n",
    )
    .unwrap();

    // First check: exits 1 (`findings`, never 4 `cli.internal`), emits exact_diag::Fix edits.
    let check1 = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["check", "app.contract", "--json"])
        .current_dir(&dir)
        .output()
        .unwrap();
    assert_eq!(
        check1.status.code(),
        Some(1),
        "expected exit 1 (findings), stderr: {}",
        String::from_utf8_lossy(&check1.stderr)
    );
    let env1: serde_json::Value = serde_json::from_slice(&check1.stdout).unwrap();
    assert_eq!(env1["verdict"], "findings");
    assert!(
        env1["findings"]
            .as_array()
            .unwrap()
            .iter()
            .all(|f| f["id"] != "cli.internal"),
        "exact check must never emit cli.internal: {env1}"
    );

    // Pipe check JSON straight into `exact fix - --json`.
    let mut fix_child = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["fix", "-", "--json"])
        .current_dir(&dir)
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    fix_child
        .stdin
        .as_mut()
        .unwrap()
        .write_all(&check1.stdout)
        .unwrap();
    let fix_out = fix_child.wait_with_output().unwrap();
    assert_eq!(
        fix_out.status.code(),
        Some(0),
        "exact fix - must succeed, stdout={}, stderr={}",
        String::from_utf8_lossy(&fix_out.stdout),
        String::from_utf8_lossy(&fix_out.stderr)
    );

    // Re-check after one-shot pipe: exits 0 (pass)!
    let check2 = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["check", "app.contract", "--json"])
        .current_dir(&dir)
        .output()
        .unwrap();
    assert_eq!(
        check2.status.code(),
        Some(0),
        "re-check after `exact check --json | exact fix -` must exit 0, stdout={}",
        String::from_utf8_lossy(&check2.stdout)
    );

    // Structured `?` hole parity in `exact check --json`: emits typed `result.holes` and
    // populates `expected` / `actual: "?"` on the `exact_diag::Diagnostic`.
    std::fs::write(
        dir.join("hole.contract"),
        "component App:\n  state msg: string = \"hi\"\n  view:\n    text(?)\n",
    )
    .unwrap();
    let check_hole = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["check", "hole.contract", "--json"])
        .current_dir(&dir)
        .output()
        .unwrap();
    assert_eq!(check_hole.status.code(), Some(1));
    let hole_env: serde_json::Value = serde_json::from_slice(&check_hole.stdout).unwrap();
    let holes = hole_env["result"]["holes"]
        .as_array()
        .expect("exact check --json must emit result.holes array");
    assert_eq!(holes.len(), 1, "{hole_env}");
    assert_eq!(holes[0]["expected"], "string", "{hole_env}");
    assert_eq!(
        holes[0]["candidates"],
        serde_json::json!(["msg"]),
        "{hole_env}"
    );
    assert_eq!(hole_env["findings"][0]["expected"], "string", "{hole_env}");
    assert_eq!(hole_env["findings"][0]["actual"], "?", "{hole_env}");

    let _ = std::fs::remove_dir_all(&dir);
}

/// Each check reads the editor buffer even when the saved entry would pass.
#[test]
fn check_admits_the_editor_buffer_for_the_selected_host_or_preview() {
    let dir = std::path::Path::new(env!("CARGO_TARGET_TMPDIR"))
        .join(format!("exact_check_buffer_{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let saved = "component App:\n  view:\n    text \"Hello\"";
    std::fs::write(dir.join("app.contract"), saved).unwrap();
    let edit = dir.join("edit");
    // iOS and Android accept a blur, so they refuse the value; the others refuse the property.
    std::fs::write(&edit, format!("{saved} filter=\"contrast(1.5)\"\n")).unwrap();
    for host in ["ios", "android", "macos", "--strict"] {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .args(["check", host, "--stdin", "--json"])
            .current_dir(&dir)
            .stdin(std::fs::File::open(&edit).unwrap())
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        assert_eq!(out.status.code(), Some(1), "{report}");
        let capability = match host {
            "ios" | "android" => "value.style.filter",
            _ => "style.filter",
        };
        assert_eq!(report["findings"][0]["actual"], capability);
        assert_eq!(report["findings"][0]["range"]["line"], 3);
    }
    // Check the opposite direction too. A valid buffer replaces an inadmissible saved file.
    std::fs::copy(&edit, dir.join("app.contract")).unwrap();
    std::fs::write(&edit, saved).unwrap();
    let out = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["check", "--strict", "--stdin", "--json"])
        .current_dir(&dir)
        .stdin(std::fs::File::open(&edit).unwrap())
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{}",
        String::from_utf8_lossy(&out.stdout)
    );
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn android_check_takes_a_collection_of_an_app_with_an_id() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    let collection = include_str!("../../contract/corpus/origin-collection.contract");
    std::fs::write(dir.path().join("notes.contract"), collection).unwrap();
    let check = |target: &[&str]| {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .args(["check", "--json"])
            .args(target)
            .current_dir(dir.path())
            .output()
            .unwrap();
        serde_json::from_slice::<serde_json::Value>(&out.stdout).unwrap()
    };
    std::fs::write(&entry, "component App:\n  view:\n    text \"Ready\"\n").unwrap();
    assert_eq!(check(&["android"])["verdict"], "pass");
    std::fs::write(
        &entry,
        "use Notes from \"./notes.contract\"\ncomponent App:\n  view:\n    Notes()\n",
    )
    .unwrap();
    assert_eq!(check(&[])["verdict"], "pass");
    let report = check(&["android"]);
    assert_eq!(report["verdict"], "findings", "{report}");
    let finding = &report["findings"][0];
    let message = finding["message"].as_str().unwrap();
    assert!(message.contains("Set `app.id` in app.json"), "{report}");
    let range = &finding["range"];
    assert_eq!(range["file"], "notes.contract");
    assert_eq!(
        &collection
            [range["start"].as_u64().unwrap() as usize..range["end"].as_u64().unwrap() as usize],
        "collection"
    );
    let manifest = r#"{"app":{"id":"com.example.notes","name":"Notes"}}"#;
    std::fs::write(dir.path().join("app.json"), manifest).unwrap();
    let report = check(&["android"]);
    assert_eq!(report["verdict"], "pass", "{report}");
}

#[test]
fn strict_check_reports_preview_refusals_at_each_use() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    let source = r#"component App:
  view:
    column -exact-layout-transition="320ms ease":
      textarea aria-label="One" field-sizing="content"
      textarea aria-label="Two" field-sizing="content"
"#;
    std::fs::write(entry, source).unwrap();
    let run = |flags: &[&str]| {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .args(["check", "--json"])
            .args(flags)
            .current_dir(dir.path())
            .output()
            .unwrap();
        serde_json::from_slice::<serde_json::Value>(&out.stdout).unwrap()
    };
    assert_eq!(run(&[])["verdict"], "pass");
    let report = run(&["--strict"]);
    assert_eq!(report["verdict"], "findings", "{report}");
    assert_eq!(report["findings"].as_array().unwrap().len(), 1, "{report}");
    let finding = &report["findings"][0];
    assert_eq!(finding["actual"], "style.field_sizing");
    assert_eq!(finding["range"]["line"], 4);
    assert_eq!(finding["related"][0]["range"]["line"], 5);

    // Startup reports the refused capability in the session diagnostic.
    let open = Command::new(env!("CARGO_BIN_EXE_exact"))
        .args(["open", "/", "--json"])
        .current_dir(dir.path())
        .output()
        .unwrap();
    let startup: serde_json::Value = serde_json::from_slice(&open.stdout).unwrap();
    assert!(!open.status.success(), "{startup}");
    if !cfg!(unix) {
        assert_eq!(startup["findings"][0]["id"], "cli.host-unsupported");
        return;
    }
    let message = startup["findings"][0]["message"].as_str().unwrap();
    assert!(
        message.contains("`field-sizing` (app.contract:4, app.contract:5)"),
        "{message}"
    );
}

#[test]
fn tool_table_refusals_locate_the_tool_names_even_when_they_share_an_action() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"component App:
  state servings = 0
  tool servingsRead reads "Read the serving count." = readCount
    returns servings
  tool dailyTotal reads "Read the daily total." = readCount
    returns servings
  action readCount:
    servings = servings
  view:
    text servings.toString()
"#;
    std::fs::write(dir.path().join("meals.contract"), source).unwrap();
    for host in ["--strict", "android", "ios", "macos"] {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(dir.path())
            .args(["check", host, "meals.contract", "--json"])
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        assert_eq!(out.status.code(), Some(1), "{report}");
        let finding = &report["findings"][0];
        assert_eq!(finding["actual"], "table.tools");
        assert_eq!(finding["related"].as_array().unwrap().len(), 1, "{finding}");
        for (range, name, line) in [
            (&finding["range"], "servingsRead", 3),
            (&finding["related"][0]["range"], "dailyTotal", 5),
        ] {
            assert_eq!(range["file"], "meals.contract");
            assert_eq!(range["line"], line);
            let at = range["start"].as_u64().unwrap() as usize;
            let end = range["end"].as_u64().unwrap() as usize;
            assert_eq!(&source[at..end], name);
        }
    }
}

#[test]
fn offline_images_report_each_mounted_source_once() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"component App:
  state count = 0
  state last = ""
  state url = "https://unserved.invalid/icon.jpg"
  state shown = true
  state fallback = false
  action fail(message: string):
    count = count + 1
    last = message
  action useFallback(message: string):
    fallback = true
  action replace:
    url = "http://unserved.invalid/next.jpg"
  action toggle:
    shown = !shown
  view:
    column:
      if shown:
        image url width=20 height=20 error=fail
      image "https://unserved.invalid/icon.jpg" width=20 height=20 error=fail
      if last == "":
        image "https://unserved.invalid/retired.jpg" error=fail
      else:
        image "https://unserved.invalid/backup.jpg" error=useFallback
      image "symbol:star" width=20 height=20 error=fail
      image "assets/icon.png" width=20 height=20 error=fail
      button "Replace" press=replace testId="replace"
      button "Toggle" press=toggle testId="toggle"
"#;
    std::fs::write(dir.path().join("app.contract"), source).unwrap();
    let cases = [false, true].map(|offline| {
        let (first, next, remounted, message) = if offline {
            (2, 3, 4, "error")
        } else {
            (0, 0, 0, "")
        };
        let test = format!(
            r#"test "unavailable image":
  clock settle
  expect state count == {first}
  expect state last == "{message}"
  expect state fallback == {offline}
  tap "replace"
  expect state count == {next}
  tap "replace"
  tap "toggle"
  expect state count == {next}
  tap "toggle"
  expect state count == {remounted}
  expect no requests
  expect no failures
"#
        );
        std::fs::write(dir.path().join("app.test.contract"), test).unwrap();
        let outputs = ["test", "verify"].map(|verb| {
            let mut cmd = Command::new(env!("CARGO_BIN_EXE_exact"));
            cmd.env_remove("EXACT_TEST_OFFLINE_IMAGES");
            if offline {
                cmd.env("EXACT_TEST_OFFLINE_IMAGES", "1");
            }
            cmd.current_dir(dir.path())
                .args([verb, "--json"])
                .output()
                .unwrap()
        });
        (offline, outputs)
    });
    let closed = Command::new(env!("CARGO_BIN_EXE_exact"))
        .current_dir(dir.path())
        .arg("close")
        .output()
        .unwrap();
    for (offline, outputs) in cases {
        let [tested, verified] = outputs.map(|out| {
            let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
            assert!(out.status.success(), "offline={offline}: {report}");
            report
        });
        let test = &tested["result"]["tests"][0];
        let claim = &verified["result"]["properties"][0];
        assert_eq!(test["carrier_asks"], 0);
        assert_eq!(claim["fact"], "unavailable image");
        assert_eq!(claim["verdict"], "held");
        assert_eq!(claim["evidence"]["walk"]["fixed"], test["inputs"]);
    }
    assert!(closed.status.success());
}

#[test]
#[cfg(unix)]
fn hostless_tests_check_record_order_in_the_declared_rust_module() {
    use std::fs;

    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let duo = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../apps/duo-lab");
    fs::create_dir_all(app.join("rust/src")).unwrap();
    for file in [
        "app.json",
        "rust/Cargo.toml",
        "rust/src/lib.rs",
        "rust/answers.json",
    ] {
        fs::copy(duo.join(file), app.join(file)).unwrap();
    }
    let source = r#"type Item = { id: number, title: string, summary: string, body: string[] }
type ImageRow = { id: number, asset: string, caption: string }
type Block = { id: number, text: string }
type Document = { blocks: Block[] }
type FeedRow = { id: number, who: string, body: string }
type KeyboardRow = { id: number }
component App:
  resource items = items() as shape Item[]
  resource rows = imageRows() as shape ImageRow[]
  resource doc = document() as shape Document
  resource feed = feed() as shape FeedRow[]
  resource keys = keyboardRows() as shape KeyboardRow[]
  view:
    text items.length.toString() testId="count"
"#;
    fs::write(
        app.join("app.test.contract"),
        r#"test "Read the Rust records":
  before data
  expect text "count" == "0"
  clock data
  expect text "count" == "24"
  expect state items.0.title == "The division region"
  expect state doc.blocks.0.id == 0
  expect no failures
test "Fail one query":
  fail call "items" as unavailable times 1
  clock settle
  expect text "count" == "0"
  expect no failures
"#,
    )
    .unwrap();
    let run = |source: &str| {
        fs::write(app.join("app.contract"), source).unwrap();
        let output = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(app)
            .args(["test", "--json"])
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        assert_eq!(output.status.code().unwrap(), report["exit_code"]);
        report
    };
    let report = run(source);
    assert_eq!(report["exit_code"], 0, "{}", report["findings"]);
    assert_eq!(report["result"]["tests"][0]["carrier_asks"], 5);
    assert_eq!(report["result"]["tests"][1]["carrier_asks"], 4);
    let refuse = |source, reason: &str| {
        let report = run(source);
        assert_eq!(report["exit_code"], 1);
        assert!(
            report["findings"][0]["message"]
                .as_str()
                .unwrap()
                .contains(reason),
            "{report}"
        );
    };
    let swapped = source.replace(
        "title: string, summary: string",
        "summary: string, title: string",
    );
    refuse(&swapped, "Rust inputs changed");
    fs::write(app.join("rust/src/lib.rs"), "").unwrap();
    refuse(source, "Rust inputs changed");
}

#[test]
fn a_disabled_press_cue_needs_no_presenter() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"component App:
  state on = false
  state query = "typed"
  action toggle:
    on = !on
    query = ""
  view:
    column:
      button "Toggle" press=toggle testId="toggle" -exact-press-haptic=(GUARD ? "none" : "none")
      text (on ? "On" : "Off") testId="status" -exact-press-haptic="impact-light"
"#;
    let entry = dir.path().join("app.contract");
    std::fs::write(
        dir.path().join("app.test.contract"),
        "test \"toggle\":\n  tap \"toggle\"\n  expect text \"status\" == \"On\"\n",
    )
    .unwrap();
    let run = |args: &[&str]| {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(dir.path())
            .args(args)
            .arg("--json")
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        (out.status.code().unwrap(), report)
    };
    for guard in ["on", "query.isEmpty()"] {
        let input = source.replace("GUARD", guard);
        std::fs::write(&entry, &input).unwrap();
        for host in ["--strict", "android", "macos", "ios"] {
            let (code, report) = run(&["check", host]);
            assert_eq!(code, 0, "{guard}: {report}");
        }
        let (code, report) = run(&["test"]);
        assert_eq!(code, 0, "{report}");

        let active = input.replace(r#"? "none""#, r#"? "selection""#)
            + r#"      text "Open diary" href="/" -exact-press-haptic="selection"
"#;
        std::fs::write(&entry, active).unwrap();
        for host in ["ios", "macos"] {
            let (code, report) = run(&["check", host]);
            assert_eq!(code, 0, "{report}");
        }
        for host in ["--strict", "android"] {
            let (code, report) = run(&["check", host]);
            assert_eq!(code, 1, "{report}");
            let finding = &report["findings"][0];
            assert_eq!(finding["actual"], "value.style.press_haptic", "{report}");
            assert_eq!(finding["range"]["line"], 9);
            assert_eq!(finding["related"].as_array().unwrap().len(), 1);
            assert_eq!(finding["related"][0]["range"]["line"], 11);
        }
    }
}

#[test]
fn host_fact_refusals_locate_only_the_incompatible_resources() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"type Valid = { locale: string }
type Unsupported = { unavailableField: string }
component App:
  resource valid = exactTime() as shape Valid
  resource first = exactTime() as shape Unsupported
  resource second = exactTime() as shape Unsupported
  view:
    column:
      text valid.locale
      text first.unavailableField
      text second.unavailableField
"#;
    std::fs::write(dir.path().join("app.contract"), source).unwrap();
    for host in ["--strict", "ios"] {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .args(["check", host, "--json"])
            .current_dir(dir.path())
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        assert_eq!(out.status.code(), Some(1), "{report}");
        let finding = &report["findings"][0];
        assert_eq!(finding["actual"], "resources.host-fact-fields");
        assert_eq!(finding["range"]["line"], 5);
        assert_eq!(finding["related"].as_array().unwrap().len(), 1);
        assert_eq!(finding["related"][0]["range"]["line"], 6);
    }
}

#[test]
fn ported_styles_and_actions_use_the_selected_host_and_grants() {
    let dir = tempfile::tempdir().unwrap();
    let source = r#"component App:
  state on = true
  action go:
    copyText("x")
    setRootFontSize("135%")
  view:
    column padding-left=(on ? "var(--exact-safe-area-inset-left)" : "0px"):
      text "Test" contextmenu=go
      text "Select" user-select="none"
      text "Turn" rotate="45deg"
      text "Hidden" visibility="hidden"
      text "Blur" filter="blur(2px)"
      text "Outline" outline-style="none"
      text "Small" font-size="0.66rem"
      text "Body" font-size="min(-exact-body, 19px)"
      text "Press" -exact-press-haptic="impact-light"
      text "Layout" -exact-layout-transition="500ms ease-in-out"
"#;
    std::fs::write(dir.path().join("app.contract"), source).unwrap();
    let check = |host: &str, grant: bool, refusal: Option<(&str, &str)>| {
        let grants = if grant {
            vec!["clipboard.write"]
        } else {
            vec![]
        };
        let manifest = serde_json::json!({
            "app": {"id":"org.example.port", "name":"Port"}, "grants": grants
        });
        std::fs::write(dir.path().join("app.json"), manifest.to_string()).unwrap();
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .args(["check", host, "--strict", "--json"])
            .current_dir(dir.path())
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        assert_eq!(
            out.status.code(),
            Some(i32::from(refusal.is_some())),
            "{report}"
        );
        if let Some((key, token)) = refusal {
            let findings = report["findings"].as_array().unwrap();
            assert_eq!(findings.len(), 1, "{report}");
            assert_eq!(findings[0]["actual"], key, "{report}");
            let range = &findings[0]["range"];
            assert_eq!(range["file"], "app.contract");
            let start = source.find(token).unwrap();
            assert_eq!(range["start"], start);
            assert_eq!(range["end"], start + token.len());
        }
    };
    check("ios", false, Some(("command.copyText", "copyText")));
    check("ios", true, None);
    check("android", true, Some(("value.style.filter", "filter")));
    check("macos", true, Some(("style.filter", "filter")));
}

#[test]
fn push_only_succeeds_for_an_explicit_local_check() {
    let dir = tempfile::tempdir().unwrap();
    let run = |args: &[&str]| {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(dir.path())
            .args(["push", "--json"])
            .args(args)
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        assert_eq!(
            out.status.success(),
            report["verdict"] == "pass",
            "{report}"
        );
        report
    };
    let manifest =
        r#"{"collections":{},"byte_store":{"min_reader_version":1,"written_version":1}}"#;
    std::fs::write(dir.path().join("current.json"), manifest).unwrap();
    std::fs::write(dir.path().join("broken.json"), "{").unwrap();
    let malformed = run(&[
        "--check",
        "--recovery",
        "current.json",
        "--candidate",
        "broken.json",
    ]);
    assert_eq!(malformed["verdict"], "usage", "{malformed}");
    assert_eq!(malformed["findings"][0]["id"], "cli.argument-malformed");
    let pair = ["--candidate", "current.json", "--recovery", "current.json"];
    for args in [&[][..], &pair[..]] {
        let report = run(args);
        assert_eq!(report["verdict"], "environment", "{report}");
        assert_eq!(report["findings"][0]["id"], "push.unavailable");
    }
    for flag in ["--candidate", "--recovery"] {
        let report = run(&["--check", flag, "current.json"]);
        assert_eq!(report["findings"][0]["id"], "cli.missing-argument");
    }
    let checked = run(&["--check"]);
    assert_eq!(checked["verdict"], "pass", "{checked}");
    assert_eq!(checked["result"]["verdict"], "admitted-no-evolution-check");
    assert_eq!(checked["result"]["published"], false);
    let checked = run(&[
        "--check",
        "--candidate",
        "current.json",
        "--recovery",
        "current.json",
    ]);
    assert_eq!(checked["verdict"], "pass", "{checked}");
    assert_eq!(checked["result"]["verdict"], "rollback-safe");
    assert_eq!(checked["result"]["published"], false);
}

#[test]
fn authored_request_stays_on_the_selected_loopback_server() {
    use std::io::{BufRead, BufReader, Read, Write};
    use std::net::TcpListener;
    use std::time::Duration;
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(
        dir.path().join("app.contract"),
        "component App:\n  view:\n    text \"OK\"\n",
    )
    .unwrap();
    let listener = TcpListener::bind("127.0.0.1:0").unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    let run = |server: &str, path: &str, status: u16| {
        std::fs::write(dir.path().join("app.test.contract"), format!(
            "test \"seed\":\n  request POST \"{path}\" {{\"title\":\"Bread\"}} as shopper expect {status}\n  expect no requests\n"
        )).unwrap();
        Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(dir.path())
            .env("EXACT_TEST_SERVER", server)
            .env("EXACT_TEST_PERSONAS", r#"{"shopper":"fixture-shopper"}"#)
            .arg("test")
            .output()
            .unwrap()
    };
    for (server, path) in [
        ("", "/items"),
        ("https://example.invalid", "/items"),
        (origin.as_str(), "//example.invalid/items"),
        (&origin, "https://example.invalid/items"),
    ] {
        let out = run(server, path, 201);
        assert!(!out.status.success());
        assert!(!String::from_utf8_lossy(&out.stderr).contains("fixture-shopper"));
    }
    let answer = std::thread::spawn(move || {
        let (mut conn, _) = listener.accept().unwrap();
        conn.set_read_timeout(Some(Duration::from_secs(5))).unwrap();
        let mut r = BufReader::new(&conn);
        let mut headers = String::new();
        while !headers.ends_with("\r\n\r\n") {
            assert_ne!(r.read_line(&mut headers).unwrap(), 0);
        }
        let mut body = [0; 17];
        r.read_exact(&mut body).unwrap();
        conn.write_all(b"HTTP/1.1 409 Conflict\r\nContent-Length: 0\r\n\r\n")
            .unwrap();
        (headers, body)
    });
    let out = run(&origin, "/items", 409);
    assert!(
        out.status.success(),
        "{}",
        String::from_utf8_lossy(&out.stderr)
    );
    let (headers, body) = answer.join().unwrap();
    assert!(headers.starts_with("POST /items HTTP/1.1"));
    assert!(headers
        .to_ascii_lowercase()
        .contains("authorization: bearer fixture-shopper\r\n"));
    assert_eq!(&body, br#"{"title":"Bread"}"#);
}

#[cfg(unix)]
#[test]
fn native_checks_and_authored_tests_bundle_single_file_settings() {
    if exact_js_ts_build::Tools::resolve().is_err() {
        return;
    }
    let app = tempfile::tempdir().unwrap();
    let write = |name: &str, text: &str| std::fs::write(app.path().join(name), text).unwrap();
    write(
        "app.json",
        r#"{"app":{"id":"dev.exact.settings","name":"Settings"},"env":["TEST_BASE"]}"#,
    );
    write("app.contract", "component App:\n  resource url = base() as shape string\n  view:\n    text url testId=\"url\"\n");
    write(
        "app.ts",
        "export function base() { return import.meta.env.TEST_BASE ?? 'unset'; }",
    );
    write(".env", "TEST_BASE=file");
    write(
        "app.test.contract",
        "test \"setting\"\n  clock settle\n  expect text \"url\" == \"process\"\n",
    );
    for args in [
        ["test", "app.test.contract"],
        ["check", "macos"],
        ["check", "linux"],
    ] {
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(app.path())
            .env("TEST_BASE", "process")
            .args(args)
            .output()
            .unwrap();
        assert!(out.status.success(), "{args:?}: {out:?}");
    }
}

#[test]
#[cfg(all(target_os = "macos", target_arch = "aarch64"))]
fn apple_refusals_name_the_developer_directory_without_the_sdk() {
    let scratch = tempfile::Builder::new().prefix("Hello").tempdir().unwrap();
    let tools = scratch.path().join("CommandLineTools");
    std::fs::create_dir(&tools).unwrap();
    let run = |args: &[&str]| {
        let output = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(scratch.path())
            .env("DEVELOPER_DIR", &tools)
            .env_remove("EXACT_REMOTE_IOS_HOST")
            .env_remove("EXACT_TOOLCHAIN_ROOT")
            .args(args)
            .arg("--json")
            .output()
            .unwrap();
        (
            output.status.code().unwrap(),
            serde_json::from_slice::<serde_json::Value>(&output.stdout).unwrap(),
        )
    };
    let (status, setup) = run(&["setup", "--check"]);
    assert_eq!(status, 0);
    let targets = &setup["result"]["targets"];
    let selected = format!("DEVELOPER_DIR selects {tools:?}.");
    for platform in ["ios", "macos"] {
        let target = &targets[platform];
        assert_eq!(target["ready"], false, "{target}");
        let remedy = target["remedy"].as_str().unwrap();
        assert!(remedy.contains(&selected), "{remedy}");
    }
    let (status, build) = run(&["build", "macos", "--release", "--unsigned"]);
    assert_eq!(status, 3);
    assert_eq!(build["findings"][0]["actual"], "setup.xcode-not-selected");
    assert_eq!(build["findings"][0]["message"], targets["macos"]["remedy"]);

    std::fs::write(
        scratch.path().join("app.contract"),
        "component Hello\n  view\n    text \"Hello\"\n",
    )
    .unwrap();
    let (status, plan) = run(&["build", "ios", "--release", "--plan"]);
    assert_eq!(status, 0, "{plan}");
    let release = &plan["result"];
    assert_eq!(release.get("build_mode"), Some(&serde_json::Value::Null));
    assert!(release["blockers"]
        .as_array()
        .unwrap()
        .contains(&targets["ios"]["remedy"]));
    let (status, plan) = run(&["build", "ios", "--plan"]);
    assert_eq!(status, 0, "{plan}");
    assert_eq!(plan["result"]["build_mode"], "local-stamp");

    // Each SDK makes only its own platform ready.
    for (sdk, ios) in [("MacOSX", false), ("iPhoneOS", true)] {
        let sdks = format!("Platforms/{sdk}.platform/Developer/SDKs/{sdk}.sdk");
        std::fs::create_dir_all(tools.join(sdks)).unwrap();
        let (_, setup) = run(&["setup", "--check"]);
        let targets = &setup["result"]["targets"];
        assert_eq!(targets["macos"]["ready"], true);
        assert_eq!(targets["ios"]["ready"], ios);
    }
}

#[test]
fn ios_tool_requires_explicit_deployment_target_and_apple_door() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(
        dir.path().join("app.contract"),
        r#"component App:
  state count = 0
  tool addNote writes additive "Add a note." = add
    returns count
  action add(title: string):
    count = count + 1
  view:
    text count.toString()
"#,
    )
    .unwrap();
    for (door, floor, reason) in [
        ("apple", true, ""),
        ("web", true, "apple door"),
        ("apple", false, "minimumOS"),
    ] {
        let mut manifest = serde_json::json!({
            "id":"org.example.notes","app":{"id":"org.example.notes","name":"Notes"},
            "intents":{"tools":{"addNote":{"title":"Add Note","apple":{},"doors":[door]}}}
        });
        if floor {
            manifest["host"] = serde_json::json!({"ios":{"minimumOS":"17.0"}});
        }
        std::fs::write(dir.path().join("app.json"), manifest.to_string()).unwrap();
        let out = Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(dir.path())
            .args(["check", "ios", "--json"])
            .output()
            .unwrap();
        let report: serde_json::Value = serde_json::from_slice(&out.stdout).unwrap();
        assert_eq!(out.status.success(), reason.is_empty(), "{report}");
        if !reason.is_empty() {
            let finding = &report["findings"][0];
            assert!(
                finding["message"].as_str().unwrap().contains(reason),
                "{report}"
            );
            assert_eq!(finding["range"]["line"], 3, "{report}");
        }
    }
}
