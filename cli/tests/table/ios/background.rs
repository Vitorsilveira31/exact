use super::{run, Files};

const FEEDS: Files = &[
    (
        "app.json",
        include_bytes!("../../../../modules/packages/background/tests/feeds/app.json"),
    ),
    (
        "app.contract",
        include_bytes!("../../../../modules/packages/background/tests/feeds/app.contract"),
    ),
    (
        "app.ts",
        include_bytes!("../../../../modules/packages/background/tests/feeds/app.ts"),
    ),
    (
        "modules/feeds/module.contract",
        include_bytes!(
            "../../../../modules/packages/background/tests/feeds/modules/feeds/module.contract"
        ),
    ),
    (
        "modules/feeds/ios/Feeds.swift",
        include_bytes!(
            "../../../../modules/packages/background/tests/feeds/modules/feeds/ios/Feeds.swift"
        ),
    ),
];

#[test]
fn only_ios_answers_the_calls_that_schedule_a_task() {
    let (out, _) = run("exact check ios", FEEDS);
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    for host in ["android", "macos", "linux", "windows"] {
        let (out, _) = run(&format!("exact check {host}"), FEEDS);
        for call in ["queryAvailability", "registerSync", "unregisterSync"] {
            let named = format!("`{call}` from `@exact/background` is not available on `{host}`");
            let refused = out.findings.iter().any(|f| f.message.contains(&named));
            assert!(refused, "{host}: {:?}", out.findings);
        }
        let permission = (out.findings.iter()).any(|f| f.message.contains("android.permission"));
        assert!(!permission, "{host}: {:?}", out.findings);
    }
}

#[test]
fn a_scheduled_task_is_declared_in_the_manifest() {
    let manifest = std::str::from_utf8(FEEDS[0].1).unwrap();
    let source = std::str::from_utf8(FEEDS[1].1).unwrap();
    let mut calls = Vec::new();
    for (index, line) in source.lines().enumerate() {
        if line.contains("taskId=") {
            calls.push(index + 1);
        }
    }
    assert_eq!(calls.len(), 2);
    for (from, to) in [
        (r#""id": "feeds""#, r#""id": "news""#),
        // The app's own module runs this kind.
        (r#""kind": "refresh""#, r#""kind": "module""#),
    ] {
        let other = manifest.replacen(from, to, 1);
        assert_ne!(other, manifest, "{from}");
        let files = [&[("app.json", other.as_bytes())][..], &FEEDS[1..]].concat();
        let (out, _) = run("exact check ios", &files);
        let undeclared = (out.findings.iter())
            .filter(|f| f.message.contains("Declare `feeds` in `background_tasks`"));
        let lines: Vec<_> = undeclared.map(|f| f.range.as_ref().unwrap().line).collect();
        assert_eq!(lines, calls, "{:?}", out.findings);
    }
}

#[test]
fn only_background_calls_in_the_ios_program_need_a_schedule() {
    let manifest = br#"{
        "app": {"id": "org.example.feeds", "name": "Feeds"},
        "host": {"ios": {}, "android": {}},
        "packages": ["@exact/background"],
        "grants": ["background.sync"]
    }"#;
    let check = |command, page: &str| {
        run(
            command,
            &[("app.json", manifest), ("app.contract", page.as_bytes())],
        )
        .0
    };
    let page = r#"use queryAvailability, BackgroundAvailability, registerSync from "@exact/background"

type Page = { platform: string }
component App:
  resource page = exactPage() as shape Page
  state id = "feeds"
  mutation can as shape BackgroundAvailability
  mutation scheduled as shape bool
  action ask:
    if page.platform == "ios":
      send can = queryAvailability()
      send scheduled = registerSync(taskId=id, minIntervalMs=21600000)
  view:
    button press=ask:
      text "Ask"
"#;
    for command in ["exact check ios", "exact check"] {
        let out = check(command, page);
        let sites: Vec<_> = out
            .findings
            .iter()
            .filter(|f| f.message.contains("Declare `refresh` in"))
            .map(|f| f.range.as_ref().unwrap())
            .map(|r| (r.file.as_str(), r.line))
            .collect();
        assert_eq!(
            sites,
            [("app.contract", 11), ("app.contract", 12)],
            "{:?}",
            out.findings
        );
    }
    let other = page.replace("== \"ios\"", "== \"android\"");
    let imported = r#"use BackgroundAvailability from "@exact/background"

component App:
  view:
    text "Feeds"
"#;
    for source in [other.as_str(), imported] {
        let out = check("exact check ios", source);
        assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    }
}
