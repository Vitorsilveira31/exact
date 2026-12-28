//! What a session and a walk do as the platform that `--target` names.
use super::*;
use exact_session::api::{Code, Op};

const PLATFORM_APP: &str = r#"use Link from "./link.contract" by platform
type Host = { platform: string }

component App:
  resource host = exactPage() as shape Host
  state seen = 0
  view:
    column:
      text host.platform testId="platform" padding=4 color="ink"
      Link()
"#;

/// A file of `Link`, whose control `clear` empties its own name.
fn link(name: &str, padding: u32) -> String {
    format!(
        r#"component Link:
  state label = "{name}"
  action clear:
    label = ""
  view:
    button press=clear testId="clear" padding={padding}:
      text label
"#
    )
}

/// A session and a walk with `--target` run the files of that platform, and a session keeps its
/// platform until it closes.
#[test]
fn a_target_selects_the_files_that_open_edit_and_verify_use() {
    let app = Copy::of("tests/apps/unnamed", "target");
    let write = |name: &str, text: &str| std::fs::write(app.0.join(name), text).unwrap();
    let read = |name: &str| std::fs::read_to_string(app.0.join(name)).unwrap();
    write("app.contract", PLATFORM_APP);
    write("app.forma", "forma links\n\ntheme\n  ink = #000000\n");
    // Only a program that reads the shared file loads its imports.
    let shared = link("Shared", 1);
    write("link.contract", &format!("use Gone from \"./gone.contract\"\n{shared}"));
    write("link.ios.contract", &link("Phone", 5));
    write("link.macos.contract", &link("Desktop", 9));
    let sources = ["link.ios.contract", "link.macos.contract"].map(read);
    let refused = |words: &[&str], reason: &str| {
        let envelope = run_any(&app.0, words);
        assert_eq!(envelope["findings"][0]["id"], "session.refused", "{envelope}");
        let message = envelope["findings"][0]["message"].as_str().unwrap();
        assert!(message.contains(reason), "{message}");
        assert_eq!(envelope["next"][0]["argv"], serde_json::json!(["exact", "close"]));
    };
    for (platform, name, file, padding) in [
        (Some("ios"), "Phone", "link.ios.contract", 5),
        (Some("macos"), "Desktop", "link.macos.contract", 9),
        (None, "Shared", "link.contract", 1),
    ] {
        if platform.is_none() {
            write("link.contract", &shared);
        }
        let target = platform.map(|platform| format!("--target={platform}"));
        let with = |words: &[&str]| -> Vec<String> {
            words.iter().map(ToString::to_string).chain(target.clone()).collect()
        };
        let words = with(&["verify", "--depth", "1"]);
        let receipt = run(&app.0, &Vec::from_iter(words.iter().map(String::as_str)));
        assert_eq!(receipt["result"]["platform"].as_str(), platform, "{receipt}");
        assert_eq!(fact(&receipt, "controls")["verdict"], "false", "{receipt}");
        // The session that verified has no engine yet. It takes the platform of its first open.
        let replay = receipt["next"].as_array().unwrap();
        assert_eq!(replay[0]["argv"], serde_json::json!(with(&["exact", "open", "/"])));
        let words = with(&["open", "/"]);
        let opened = run_any(&app.0, &Vec::from_iter(words.iter().map(String::as_str)));
        assert_eq!(opened["exit_code"], 0, "{opened}");
        let shown = || run_any(&app.0, &["show"])["result"]["texts"].to_string();
        let opened = shown();
        assert!(opened.contains(name), "{opened}");
        assert!(opened.contains(platform.unwrap_or("web")), "{opened}");
        let inspected = run_any(&app.0, &["inspect", "clear"]);
        assert_eq!(inspected["result"]["place"]["file"], file, "{inspected}");
        assert!(inspected.to_string().contains(&format!("padding={padding}")), "{inspected}");
        let made = run_any(&app.0, &["lookup", &format!("{file}:6")]);
        assert_eq!(made["result"]["nodes"][0]["test_id"], "clear", "{made}");

        let value = (padding + 10).to_string();
        let ink = format!("#0000{value:0>2}");
        for words in [
            &["wait", "--state", "seen == 0", "--within", "5000"][..],
            &["set-style", "platform", "--property", "padding", "--value", "3"],
            &["select", "platform"],
            &["set-style", "--property", "padding", "--value", &value],
            &["set-token", "ink", "--value", &ink],
        ] {
            let edited = run_any(&app.0, words);
            assert_eq!(edited["exit_code"], 0, "{edited}");
        }
        // An edit that would not compile either is refused for its file first.
        let words = ["set-style", "clear", "--property", "padding", "--value=-5"];
        let elsewhere = run_any(&app.0, &words);
        assert_eq!(elsewhere["findings"][0]["id"], "session.no-target", "{elsewhere}");
        assert!(read("app.contract").contains(&format!("padding={value} ")));
        assert!(read("app.forma").contains(&ink));
        assert_eq!(shown(), opened);

        let running = match platform {
            Some(platform) => format!("This session runs the app as {platform}."),
            None => "This session runs the app without a target.".into(),
        };
        for other in [None, Some("--target=ios"), Some("--target=macos")] {
            if other != target.as_deref() {
                refused(&[&["open", "/"][..], other.as_slice()].concat(), &running);
            }
        }
        assert_eq!(run_any(&app.0, &["press", "clear"])["exit_code"], 0);
        assert!(!shown().contains(name));
        assert_eq!(run_any(&app.0, &["close"])["exit_code"], 0);
    }
    assert_eq!(["link.ios.contract", "link.macos.contract"].map(read), sources);

    for words in [
        &["open", "web", "/", "--target=ios"][..],
        &["open", "ios", "/", "--target=macos"],
        &["verify", "--target=mac"],
    ] {
        let envelope = run_any(&app.0, words);
        assert_eq!(envelope["findings"][0]["id"], "cli.argument-malformed", "{envelope}");
    }
}

/// A target needs neither the files nor the checks of the other platforms that `app.json` names,
/// and an edit takes the package calls of its files.
#[test]
fn a_target_leaves_out_the_faults_of_other_platforms() {
    let app = Copy::of("tests/apps/unnamed", "target-hosts");
    let write = |name: &str, text: &str| {
        std::fs::write(app.0.join(name), text.replace("{scope}", "@exact")).unwrap()
    };
    write(
        "app.json",
        r#"{"app":{"id":"test.links","name":"Links"},"host":{"ios":{},"macos":{}},
            "packages":["{scope}/in-app-browser"]}"#,
    );
    write("app.contract", PLATFORM_APP);
    write("app.forma", "forma links\n\ntheme\n  ink = #000000\n");
    write("link.contract", &format!("use Gone from \"./gone.contract\"\n{}", link("Shared", 1)));
    let browse = r#"use { openBrowser, BrowserResult } from "{scope}/in-app-browser"

component Link:
  mutation page as shape BrowserResult
  action browse:
    send page = openBrowser(url="https://example.com")
  view:
    button "Browse" press=browse testId="browse"
"#;
    write("link.macos.contract", browse);
    let refused = |words: &[&str]| run_any(&app.0, words)["findings"][0]["id"].clone();
    assert_eq!(refused(&["verify"]), "check.finding");
    assert_eq!(refused(&["verify", "--target=mac"]), "cli.argument-malformed");
    let receipt = run(&app.0, &["verify", "--target=macos", "--depth", "1"]);
    assert_eq!(receipt["result"]["platform"], "macos", "{receipt}");
    // An unknown name starts no engine, so the session still takes the platform of its first open.
    let dir = exact_session::default_dir(&app.0.canonicalize().unwrap()).unwrap();
    let client = exact_session::client::Client::connect(&dir).unwrap();
    let unknown = client.call(Op::RunAs("mac".into())).unwrap_err();
    assert_eq!(unknown.code, Code::Malformed, "{unknown:?}");
    drop(client);
    for words in [
        &["open", "/", "--target=macos"][..],
        &["set-style", "platform", "--property", "padding", "--value", "12"],
    ] {
        let envelope = run_any(&app.0, words);
        assert_eq!(envelope["exit_code"], 0, "{envelope}");
    }
    let edited = std::fs::read_to_string(app.0.join("app.contract")).unwrap();
    assert_eq!(edited, PLATFORM_APP.replace("padding=4", "padding=12"));
}

/// Only the web and the native hosts open a socket, so an edit must compile for the target too.
#[test]
fn an_edit_as_the_web_keeps_a_socket() {
    let app = Copy::of("tests/apps/unnamed", "target-socket");
    let write = |name: &str, text: &str| std::fs::write(app.0.join(name), text).unwrap();
    write(
        "app.json",
        r#"{"app":{"id":"test.feed","name":"Feed"},
            "grants":["net.websocket wss://stream.example.com"],
            "event_streams":{"last":{"on_event":"record"}}}"#,
    );
    let source = r#"type Book = { price: number }
source book() -> Book:
  url "wss://stream.example.com/ws"

component App:
  resource last = book() as shape Book?
  state status = "Connecting"
  action record:
    status = "Live"
  view:
    text status testId="status" padding=4
"#;
    write("app.contract", source);
    for words in [
        &["open", "/", "--target=web"][..],
        &["set-style", "status", "--property", "padding", "--value", "12"],
    ] {
        let envelope = run_any(&app.0, words);
        assert_eq!(envelope["exit_code"], 0, "{envelope}");
    }
    let edited = std::fs::read_to_string(app.0.join("app.contract")).unwrap();
    assert_eq!(edited, source.replace("padding=4", "padding=12"));
}
