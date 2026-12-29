use super::{finding, finding_sites, run, with_android_driver, Files};

#[path = "ios/background.rs"]
mod background;
#[path = "ios/events.rs"]
mod events;
#[path = "ios/percentages.rs"]
mod percentages;

#[test]
fn native_targets_report_each_unlinked_gap_at_its_authored_span() {
    let source = r#"component App:
  state n = 0
  view:
    column gap=(n == 0 ? "24px" : `calc(10vw + ${n}px)`):
      row row-gap=`calc(10vw + ${n}px)`
"#;
    let repaired = source.replace("`calc(10vw + ${n}px)`", "`${n}px`");
    for command in [
        "exact check ios",
        "exact check android",
        "exact check macos",
        "exact build ios --release --plan",
        "exact build android --release --plan",
    ] {
        let errors = run(command, &[("app.contract", source.as_bytes())])
            .0
            .findings;
        assert_eq!(errors.len(), 2, "{command}: {errors:?}");
        for (error, name) in errors.iter().zip(["gap", "row-gap"]) {
            assert!(error.message.contains(" for column-gap, row-gap.") || name == "row-gap");
            let range = error.range.as_ref().unwrap();
            assert_eq!(&source[range.start..range.end], name);
            assert_eq!(error.actual.as_deref(), Some("style-binding.computed"));
            assert!(error.expected.as_ref().unwrap().contains("pixel"));
        }
        if command.starts_with("exact check") {
            let (outcome, ..) = run(command, &[("app.contract", repaired.as_bytes())]);
            assert_eq!(outcome.exit_code, 0, "{command}");
        }
    }
}

#[test]
fn native_targets_shrink_one_line_of_plain_text() {
    let source = |view: &str| format!("component App:\n  view:\n    {view}\n");
    let line = source(r#"text "A" white-space="nowrap" text-fit="shrink 90%""#);
    let title = source(r#"button "A" id="a" white-space="nowrap" text-fit="shrink 90%""#);
    for host in ["ios", "android", "macos", "linux", "windows"] {
        let check = |source: &str| {
            run(
                &format!("exact check {host}"),
                &[("app.contract", source.as_bytes())],
            )
            .0
        };
        let out = check(&line);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        let out = check(&title);
        let [error] = &out.findings[..] else {
            panic!("{host}: {:?}", out.findings)
        };
        let range = error.range.as_ref().unwrap();
        assert_eq!(&title[range.start..range.end], "text-fit", "{host}");
        let repair = error.expected.as_deref().unwrap_or(&error.message);
        assert!(repair.contains("text-overflow"), "{host}: {repair}");
        for native in [
            r#"button "A" buttonStyle="bordered" white-space="nowrap" text-fit="shrink 90%""#,
            r#"button appearance="auto" white-space="nowrap":
      image "symbol:search"
      text "A" text-fit="shrink 90%""#,
        ] {
            let out = check(&source(native));
            let apple = ["ios", "macos"].contains(&host);
            assert_eq!(out.exit_code == 0, apple, "{host}: {:?}", out.findings);
            let fits = out.findings.iter().any(|f| {
                let repair = f.expected.as_deref().unwrap_or(&f.message);
                f.message.contains("text-fit") && repair.contains(r#"button appearance="none""#)
            });
            assert!(apple || fits, "{host}: {:?}", out.findings);
        }
        // UIKit and AppKit wrap this title or stack the two, and shrink neither.
        for refused in [
            r#"button "A" buttonStyle="bordered" text-fit="shrink 90%""#,
            r#"button buttonStyle="bordered" flex-direction="column" white-space="nowrap" text-fit="shrink 90%":
      text "A"
      text "B""#,
        ] {
            assert_ne!(check(&source(refused)).exit_code, 0, "{host}: {refused}");
        }
    }
}

#[test]
fn a_timer_that_waits_names_the_hosts_that_run_it() {
    let source = |timer: &str| {
        format!("component App:\n  state n = 0\n  task beat when n < 9:\n    {timer}\n  action tick:\n    n = n + 1\n  view:\n    text `${{n}}`\n")
    };
    for host in ["ios", "android", "macos", "linux"] {
        let check = |timer: &str| {
            let source = source(timer);
            let command = format!("exact check {host}");
            run(&command, &[("app.contract", source.as_bytes())]).0
        };
        for wait in ["frame", "update", "scrollend", "idle"] {
            let out = check(&format!("after(1, tick, wait={wait})"));
            if (host, wait) == ("macos", "update") {
                assert_eq!(out.exit_code, 0, "{:?}", out.findings);
                continue;
            }
            let repair = out.findings[0].expected.as_deref().unwrap_or_default();
            assert!(
                repair.contains(&format!("`wait={wait}`")),
                "{host}: {repair}"
            );
        }
        for instead in ["after(1, tick)", "every(frame, tick)"] {
            let out = check(instead);
            assert_eq!(out.exit_code, 0, "{host} {instead}: {:?}", out.findings);
        }
    }
}

#[test]
fn a_host_typesets_a_text_in_its_language() {
    let source = "component App:\n  view:\n    text \"骨\" lang=\"ja\"\n";
    let manifest = br#"{"app":{"id":"org.example.language","name":"Language"}}"#;
    let files = [
        ("app.contract", source.as_bytes()),
        ("app.json", manifest.as_slice()),
    ];
    for host in ["web", "android", "linux", "ios", "macos", "windows"] {
        let (out, _) = run(&format!("exact check {host}"), &files);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}

#[test]
fn the_choice_guides_checklist_passes_the_ios_check() {
    let guide = include_str!("../../../contract/cli/src/vocab/concepts.md");
    let (_, example) = guide.split_once("A checklist every host accepts:").unwrap();
    let example = example.split("```").nth(1).unwrap();
    let example = example.strip_prefix("contract\n").unwrap();
    let manifest = br#"{"app":{"id":"org.example.checklist","name":"Checklist"}}"#;
    let files = [
        ("app.contract", example.as_bytes()),
        ("app.json", manifest.as_slice()),
    ];
    let mut refused = Vec::new();
    for host in ["ios", "macos", "android", "linux", "windows", "web"] {
        let command = format!("exact check {host}");
        let out = run(&command, &files).0;
        if out.exit_code != 0 {
            refused.push((host, out.findings));
        }
    }
    assert!(refused.is_empty(), "{refused:?}");
    let plain = "component App:\n  state on = false\n  action set(v: bool):\n    on = v\n  view:\n    input type=\"checkbox\" checked=on change=set aria-label=\"Milk\"\n";
    let out = run("exact check ios", &[("app.contract", plain.as_bytes())]).0;
    assert_ne!(out.exit_code, 0);
}

#[test]
fn a_line_is_cut_in_its_middle_where_the_target_can_draw_it() {
    let source = |view: &str| {
        format!("component App:\n  view:\n    {view} overflow=\"hidden\" text-overflow=\"-exact-middle\"\n")
    };
    let line = source(r#"text "lesson-01.pdf" white-space="nowrap""#);
    let paragraph = source(r#"text "lesson-01.pdf" line-clamp=1"#);
    let title = source(r#"button "lesson-01.pdf" id="lesson" white-space="nowrap""#);
    let nowrap = r#"`white-space="nowrap"`"#;
    let other = "a `text` of its own";
    for (host, line_repair, repair) in [
        ("ios", None, nowrap),
        ("macos", None, nowrap),
        ("android", None, nowrap),
        ("linux", None, nowrap),
        ("windows", Some(other), other),
        ("web", Some(other), other),
    ] {
        for (source, repair) in [
            (&line, line_repair),
            (&paragraph, Some(repair)),
            (&title, Some(repair)),
        ] {
            let command = format!("exact check {host}");
            let out = run(&command, &[("app.contract", source.as_bytes())]).0;
            let Some(repair) = repair else {
                assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
                continue;
            };
            let [error] = &out.findings[..] else {
                panic!("{host}: {:?}", out.findings)
            };
            let range = error.range.as_ref().unwrap();
            assert_eq!(&source[range.start..range.end], "text-overflow", "{host}");
            assert!(error.message.contains(repair), "{host}: {}", error.message);
        }
    }
    // A value that is only known at run time can become this one.
    let open = r#"component App:
  state cut = "-exact-middle"
  action typed(value: string):
    cut = value
  view:
    column:
      input value=cut input=typed aria-label="Cut"
      text "lesson-01.pdf" white-space="nowrap" overflow="hidden" text-overflow=cut
"#;
    let out = run("exact check windows", &[("app.contract", open.as_bytes())]).0;
    let refused = out.findings.iter().any(|f| f.message.contains(other));
    assert!(refused, "{:?}", out.findings);
}

#[test]
fn two_finger_world_refusal_points_to_the_undeclared_entry() {
    let manifest = br#"{
      "app": {"id":"org.exact.game","name":"Game"},
      "worlds": {"garden":"exact-game-plant-life"},
      "apple": {"twoFingerWorlds":["garden","w\u006frld"]}
    }"#;
    let files: super::Files = &[
        ("app.json", manifest),
        (
            "app.contract",
            b"component App:\n  view:\n    text \"Ready\"\n",
        ),
    ];
    for cmd in [
        "exact check ios --strict",
        "exact build ios --plan",
        "exact build ios --release --plan",
    ] {
        let (out, _) = run(cmd, files);
        assert_eq!(out.exit_code, 1, "{cmd}: {:?}", out.findings);
        let error = finding(&out, "apple.twoFingerWorlds").unwrap();
        assert_eq!(error.id, "check.finding");
        let range = error.range.as_ref().unwrap();
        assert_eq!(range.file, "app.json");
        assert_eq!(&manifest[range.start..range.end], br#""w\u006frld""#);
    }
}

#[test]
fn multi_touch_worlds_are_refused_by_name_where_they_do_not_run() {
    let app = |names: &str| {
        format!(
            r#"{{"app":{{"id":"org.exact.game","name":"Game"}},"worlds":{{"world":"exact-game-dice"}},"multiTouchWorlds":{names}}}"#
        )
    };
    let check = |host: &str, names: &str| {
        let contract = b"component App:\n  view:\n    text \"Ready\"\n";
        let manifest = app(names);
        let files: super::Files = &[
            ("app.json", manifest.as_bytes()),
            ("app.contract", contract),
        ];
        run(&format!("exact check {host}"), files).0
    };
    for (host, instead) in [
        ("macos", "reads with `pointers()`"),
        ("linux", "reads with `pointers()`"),
        ("windows", "reads with `pointers()`"),
    ] {
        let out = check(host, r#"["world"]"#);
        assert_eq!(out.exit_code, 1, "{host}: {:?}", out.findings);
        let refused = finding(&out, "multiTouchWorlds").unwrap();
        assert!(refused.message.contains(instead), "{}", refused.message);
        assert!(finding(&check(host, "[]"), "multiTouchWorlds").is_none());
    }
    for host in ["web", "android", "ios"] {
        let out = check(host, r#"["world"]"#);
        let warned = finding(&out, "multiTouchWorlds").map(|found| found.message.as_str());
        let opt_in = "Set `multiTouch: true` in the game's page.mjs";
        assert_eq!(warned.is_some(), host == "web", "{:?}", out.findings);
        assert!(warned.is_none_or(|why| why.contains(opt_in)), "{warned:?}");
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        let undeclared = check(host, r#"["world","garden"]"#);
        assert_eq!(undeclared.exit_code, 1);
        let why = "Declare `garden` in `worlds`";
        let named = undeclared.findings.iter().any(|f| f.message.contains(why));
        assert!(named, "{:?}", undeclared.findings);
    }
}

#[test]
fn a_game_canvas_refuses_arguments_on_each_host_with_games() {
    let manifest =
        br#"{"app":{"id":"org.exact.game","name":"Game"},"worlds":{"world":"chronobounce"}}"#;
    let plain = r#"type Hud = {
  score: number, combo: number, bestStreak: number, shotsLeft: number, chimesRemaining: number,
  aimDeg: number, shardsCarried: number, inFlight: bool, won: bool, note: string,
}
component App:
  resource hud = exactSurface("world") as shape Hud
  view:
    canvas surface=world() width="100%" height="100%":
      text hud.note
"#;
    let passing = plain.replace("world()", "world(seed=7)");
    let web_only = plain
        .replace("component App:\n", "type Page = { platform: string }\ncomponent App:\n  resource page = exactPage() as shape Page\n")
        .replace("    canvas surface=world() width=\"100%\" height=\"100%\":\n      text hud.note\n", "    column:\n      if page.platform == \"web\":\n        canvas surface=world(seed=7) height=80\n      else:\n        canvas surface=world() height=80\n      text hud.note\n");
    let why = "surface \"world\" is a game, which takes no arguments. Write surface=world(), and send each value with postMessage(text, \"world\").";
    for host in ["ios", "macos", "android", "linux", "web"] {
        let check = |source: &str| {
            let files: super::Files =
                &[("app.json", manifest), ("app.contract", source.as_bytes())];
            let (out, _) = run(&format!("exact check {host}"), files);
            let messages: Vec<_> = out.findings.into_iter().map(|f| f.message).collect();
            (out.exit_code, messages)
        };
        assert_eq!(check(plain).0, 0, "{host}: {:?}", check(plain).1);
        assert_eq!(check(&passing), (1, vec![why.to_owned()]), "{host}");
        // A game on Linux reads no page.
        if host != "linux" {
            let (code, messages) = check(&web_only);
            assert_eq!(code == 1, host == "web", "{host}: {messages:?}");
        }
    }
}

#[test]
fn ios_accepts_intersection_list_edges_and_offsets() {
    let source = r#"component App:
  state count = 10
  action loadMore:
    count = min(count + 10, 50)
  view:
    list virtualized=true height=200 estimated-item-height=44:
      for i in range(min(count, 50)) key=i:
        text `Row ${i}` height=44 intersect=loadMore
"#;
    let (web, _) = run(
        "exact check web",
        &[
            (
                "app.json",
                br#"{"app":{"id":"com.example.feed","name":"Feed"}}"#,
            ),
            ("app.contract", source.as_bytes()),
        ],
    );
    assert_eq!(web.exit_code, 0, "{:?}", web.findings);
    let (ios, _) = run("exact check ios", &[("app.contract", source.as_bytes())]);
    assert_eq!(ios.exit_code, 0, "{:?}", ios.findings);
    let fixed = source
        .replace(" intersect=loadMore", "")
        .replace("list virtualized", "list reachend=loadMore virtualized");
    let offsets = r#"component App:
  state top = 0
  action moved(x: number, y: number):
    top = y
  view:
    scroll height=200 scroll=moved:
      text `Offset ${top}` height=600
"#;
    for repair in [fixed.as_str(), offsets] {
        let (ios, _) = run("exact check ios", &[("app.contract", repair.as_bytes())]);
        assert_eq!(ios.exit_code, 0, "{:?}", ios.findings);
    }
}

#[test]
fn ios_accepts_the_measured_size_of_a_container_and_a_label() {
    let source = r#"component App:
  state w = 0
  state tab = 0
  action sized(width: number, height: number):
    w = width
  action labelled(width: number, height: number):
    tab = width
  view:
    column resize=sized:
      text `${w}`
      text "Today" align-self="flex-start" resize=labelled
      view width=tab height=2 background-color="AccentColor"
"#;
    let (ios, _) = run("exact check ios", &[("app.contract", source.as_bytes())]);
    assert_eq!(ios.exit_code, 0, "{:?}", ios.findings);
}

#[test]
fn a_text_says_that_it_is_cut_where_the_host_can_tell() {
    let app = br#"component App:
  state cut = false
  action check(truncated: bool):
    cut = truncated
  view:
    column:
      text "A definition of several lines" line-clamp=2 truncationchange=check
      if cut:
        text "Show full meaning"
"#;
    let files: super::Files = &[
        ("app.contract", app),
        (
            "app.json",
            br#"{"app":{"id":"org.example.cards","name":"Cards"}}"#,
        ),
    ];
    for host in ["ios", "android", "macos", "web", "linux", "windows"] {
        let (out, _) = run(&format!("exact check {host}"), files);
        let tells = !matches!(host, "linux" | "windows");
        assert_eq!(out.exit_code == 0, tells, "{host}: {:?}", out.findings);
        let remedy = out.findings.iter().any(|f| {
            let hint = f.expected.as_deref().unwrap_or_default();
            let diagnostic = format!("{} {hint}", f.message).to_lowercase();
            diagnostic.contains("always offer the full text")
        });
        assert_eq!(remedy, !tells, "{host}: {:?}", out.findings);
    }
}

#[test]
fn module_refusal_names_only_unlinked_calls_and_explains_the_repair() {
    let entry = br#"use PartitionSummary, listPartitions as browse from "@exact/webview"
use scheduleLocal from "@exact/notifications"
use writeText from "@exact/clipboard"
component Recorder:
  mutation saved as shape PartitionSummary[]
  action record:
    writeText(text="Recording")
    send saved = browse()
    scheduleLocal(id="meal", title="Log a meal")
  view:
    button "Record" press=record
"#;
    let manifest = br#"{
      "app": {"id": "com.example.sample", "name": "Sample"},
      "host": {"ios": {}},
      "packages": ["@exact/webview", "@exact/notifications", "@exact/clipboard"],
      "grants": ["webview.partition.admin", "webview.partition.attach", "notifications.deliver", "clipboard.write"]
    }"#;
    let (out, _) = run(
        "exact check ios",
        &[("app.json", manifest), ("app.contract", entry)],
    );
    assert_eq!(out.exit_code, 1);
    assert_eq!(finding_sites(&out, "modules.send"), [("app.contract", 8)]);
    let d = finding(&out, "modules.send").unwrap();
    assert_eq!(out.result["errors"], 1);
    let consequences: Vec<_> = d
        .consequences
        .iter()
        .map(|c| c.actual.as_deref().unwrap())
        .collect();
    assert_eq!(consequences, ["completion.modules", "send.modules"]);
    for detail in [
        "no linked provider",
        "`listPartitions` from `@exact/webview`",
    ] {
        assert!(d.message.contains(detail), "{d:?}");
    }
    assert!(!d.message.contains("clipboard") && !d.message.contains("scheduleLocal"));
    let repair = d.expected.as_deref().unwrap();
    assert!(repair.contains("exact module new") && repair.contains("modules/<slug>/ios/"));
    let exact_diag::Action::Command { argv } = &d.fixes[0].action else {
        panic!("expected module help in {d:?}");
    };
    assert_eq!(argv, &["exact", "help", "module"]);
}

#[test]
fn a_package_beside_a_canvas_drawn_in_rust_is_marked_where_it_is_used() {
    let source = r#"use Map, MapCenter from "@exact/maps"
use setAppBadge as count from "@exact/notifications"
component App:
  action go:
    count(count=2)
  view:
    column:
      button "Go" press=go
      canvas surface=rectangle(2) width=100 height=100
      map center=MapCenter(latitude=1, longitude=2) zoom=12 width=100 height=100
"#;
    let manifest = br#"{
      "app": {"id": "org.example.beside", "name": "Beside"},
      "packages": ["@exact/maps", "@exact/notifications"],
      "grants": ["notifications.deliver"]
    }"#;
    let check = |source: &str| {
        run(
            "exact check ios",
            &[
                ("app.json", manifest),
                ("app.contract", source.as_bytes()),
                ("data/Cargo.toml", b""),
            ],
        )
        .0
    };
    let plain = check(&source.replace(
        "      canvas surface=rectangle(2) width=100 height=100\n",
        "",
    ));
    assert_eq!(plain.exit_code, 0, "{:?}", plain.findings);
    let out = check(source);
    assert_ne!(out.exit_code, 0);
    for (key, line, what) in [
        ("modules.send", 5, "`setAppBadge`"),
        ("host.ios.native-views", 10, "the `map` view"),
    ] {
        assert_eq!(finding_sites(&out, key), [("app.contract", line)]);
        let repair = format!("Remove {what} or each `canvas` that `data/` draws.");
        let found = finding(&out, key).unwrap();
        assert_eq!(found.expected.as_deref(), Some(&*repair), "{found:?}");
    }
    assert_eq!(out.findings.len(), 2, "{:?}", out.findings);
}

#[test]
fn a_module_linked_ahead_of_use_builds_with_a_world() {
    let manifest = br#"{
      "app": {"id": "org.example.beside", "name": "Beside"},
      "packages": ["local/ping"],
      "link": ["local/ping"],
      "worlds": {"world": "exact-game-vector-swarm"}
    }"#;
    let files: Files<'_> = &[
        ("app.json", manifest),
        (
            "app.contract",
            b"component App:\n  view:\n    canvas surface=world() width=40 height=40\n",
        ),
        (
            "modules/ping/module.contract",
            b"module:\n  async read() -> string\n",
        ),
        ("modules/ping/ios/Ping.swift", b""),
    ];
    let (checked, _) = run("exact check ios", files);
    assert_eq!(checked.exit_code, 0, "{:?}", checked.findings);
    for mode in ["", " --release"] {
        let (out, _) = run(
            &format!("exact build ios --plan --sdk simulator{mode}"),
            files,
        );
        assert_eq!(out.exit_code, 0, "{:?}", out.findings);
        assert_eq!(out.result["state"], "prepared");
        assert_eq!(out.result["release"], !mode.is_empty());
    }

    let mut app: serde_json::Value = serde_json::from_slice(manifest).unwrap();
    app.as_object_mut().unwrap().remove("link");
    let mut unused = files.to_vec();
    let manifest = app.to_string();
    unused[0].1 = manifest.as_bytes();
    let (out, _) = run("exact build ios --plan --sdk simulator", &unused);
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    assert_eq!(out.result["module_link"], false);
    assert!(out.result["native_reasons"]
        .as_array()
        .is_some_and(|r| !r.is_empty()));
}

#[test]
fn names_the_refused_touch_action_and_admits_each_literal_repair() {
    let source = r#"component App:
  view:
    row touch-action="pan-left pan-y":
      text "Entry"
"#;
    let files = [("app.contract", source.as_bytes())];
    let (out, _) = run("exact check ios", &files);
    assert_eq!(out.exit_code, 1);
    let [error] = out.findings.as_slice() else {
        panic!("{:?}", out.findings)
    };
    let range = error.range.as_ref().unwrap();
    assert_eq!(
        (range.file.as_str(), range.line, range.column),
        ("app.contract", 3, 9)
    );
    assert_eq!(&source[range.start..range.end], "touch-action");
    assert_eq!(
        error.actual.as_deref(),
        Some("host.ios.node.0.style.touch_action")
    );
    assert!(
        error.message.contains(r#"touch-action="pan-left pan-y""#),
        "{error:?}"
    );
    let repair = error.expected.as_deref().unwrap();
    for value in ["auto", "none", "pan-x", "pan-y"] {
        assert!(repair.contains(value), "{repair}");
        let fixed = source.replace("pan-left pan-y", value);
        let (out, _) = run("exact check ios", &[("app.contract", fixed.as_bytes())]);
        assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    }
    let (plan, _) = run("exact build ios --plan", &files);
    let reasons = plan.result["native_reasons"].as_array().unwrap();
    let reason = reasons
        .iter()
        .find(|r| r["kind"] == "uikit_style_unsupported")
        .unwrap();
    let detail = reason["detail"].as_str().unwrap();
    assert!(detail.contains("app.contract:3:9"), "{detail}");
    assert!(
        detail.contains(&error.message) && detail.contains(repair),
        "{detail}"
    );
}

#[test]
fn refused_touch_action_keeps_the_controls_own_error() {
    let app = br#"component App:
  view:
    input type="time" step="30" touch-action="pan-left pan-y" aria-label="Time"
"#;
    let (out, _) = run("exact check ios", &[("app.contract", app)]);
    assert!(finding(&out, "host.ios.node.0.style.touch_action").is_some());
    assert!(finding(&out, "host.ios.time-step").is_some());
}

#[test]
fn distinguishes_computed_touch_action_from_other_computed_styles() {
    let source = r#"component App:
  state active = false
  state custom = "visible"
  view:
    column:
      row touch-action=(active ? "auto" : "pan-left pan-y")
      row touch-action="pan-y"
"#;
    let overflow = r#"      row overflow-x=(active ? "hidden" : custom)"#;
    let mixed = format!("{source}{overflow}\n");
    let (out, _) = run("exact check ios", &[("app.contract", mixed.as_bytes())]);
    let key = "host.ios.node.1.style.touch_action";
    let refusal = finding(&out, key).unwrap();
    for choice in ["auto", "pan-left pan-y"] {
        assert!(refusal.message.contains(choice), "{refusal:?}");
    }
    assert!(refusal.expected.as_deref().unwrap().contains("literal"));
    assert_eq!(finding_sites(&out, key), [("app.contract", 6)]);
    assert_eq!(
        finding_sites(&out, "style-binding.computed"),
        [("app.contract", 8)]
    );
    assert_eq!(out.result["errors"], 2);
    let (single, _) = run("exact check ios", &[("app.contract", source.as_bytes())]);
    assert_eq!(single.result["errors"], 1);
    assert!(finding(&single, key).is_some());
}

#[test]
fn shortcut_warnings_follow_host_support() {
    let source = br#"routes nav:
  home "/"
component App:
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      text "Trips"
"#;
    let manifest = br#"{
      "app": {"id": "com.example.trips", "name": "Trips"},
      "shortcuts": [{"name": "Trips", "url": "/"}],
      "file_handlers": []
    }"#;
    let files: super::Files = &[("app.contract", source), ("app.json", manifest)];
    assert!(run("exact check ios", files).0.findings.is_empty());
    for host in ["android", "macos"] {
        let (out, _) = run(&format!("exact check {host}"), files);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        let [warning] = out.findings.as_slice() else {
            panic!("{host}: {:?}", out.findings);
        };
        assert_eq!(warning.id, "check.warning");
        assert_eq!(warning.actual.as_deref(), Some("shortcuts"));
    }
    assert!(run("exact check web", files).0.findings.is_empty());

    let manifest = br#"{
      "app": {"id":"org.example.reader","name":"Reader"},
      "file_handlers":[{"action":"/","accept":{"application/epub+zip":[".epub"]}}],
      "launch_handler":{"client_mode":"navigate-new"},
      "grants":["fs.read doc:/"]
    }"#;
    let files: Files = &[("app.contract", source), ("app.json", manifest)];
    assert!(run("exact check macos", files).0.findings.is_empty());
    for cmd in [
        "exact build macos --plan --host-pack pack",
        "exact build macos --plan --export-host-pack",
        "exact check macos --host-pack pack",
    ] {
        let (pack, _) = run(cmd, files);
        assert_ne!(pack.exit_code, 0, "{cmd}");
        assert!(
            pack.findings
                .iter()
                .any(|f| f.actual.as_deref() == Some("file_handlers")
                    && f.message.contains("standalone")),
            "{cmd}: {:?}",
            pack.findings
        );
    }
    let web = br#"{
      "app": {"id":"org.example.reader","name":"Reader"},
      "file_handlers":[{"action":"/","accept":{"image/png":[".png"]}}],
      "launch_handler":{"client_mode":"navigate-existing"}
    }"#;
    let shared: Files = &[("app.contract", source), ("app.json", web)];
    assert_eq!(run("exact check web", shared).0.exit_code, 0);
    for cmd in ["exact check macos", "exact build macos --plan"] {
        let (out, _) = run(cmd, shared);
        let finding = &out.findings[0];
        assert_eq!(finding.actual.as_deref(), Some("file_handlers"));
        assert!(finding.message.contains("navigate-new"));
        assert_eq!(finding.range.as_ref().unwrap().file, "app.json");
    }
    assert_eq!(
        run("exact check ios", files).0.findings[0]
            .actual
            .as_deref(),
        Some("file_handlers")
    );
}

#[test]
fn ios_warns_only_for_purposes_missing_from_the_selected_providers() {
    let source = br#"use allowed from "local/where"
use scan from "local/camera"
component App:
  mutation answer as shape bool
  action locate:
    send answer = allowed()
  action capture:
    send answer = scan()
  view:
    column:
      button "Locate" press=locate
      button "Scan" press=capture
"#;
    let manifest = br#"{
      "app": {"id": "com.example.map", "name": "Map"},
      "packages": ["local/where", "local/camera"],
      "grants": ["geolocation", "media.camera"],
      "apple": {"permissions": {
        "NSCameraUsageDescription": "Scan an item.",
        "NSMicrophoneUsageDescription": "Record a note.",
        "NSLocationWhenInUseUsageDescription": "Show nearby items."
      }}
    }"#;
    let files: super::Files = &[
        ("app.contract", source),
        ("app.json", manifest),
        (
            "modules/where/module.contract",
            b"module:\n  requires geolocation\n  async allowed() -> bool\n",
        ),
        ("modules/where/ios/Where.swift", b""),
        (
            "modules/camera/module.contract",
            b"module:\n  requires media.camera\n  present scan() -> bool\n",
        ),
        ("modules/camera/ios/Camera.swift", b""),
    ];
    let microphone = "apple.permissions.NSMicrophoneUsageDescription";
    for cmd in ["exact check ios", "exact build ios --release --plan"] {
        let (out, _) = run(cmd, files);
        assert_eq!(out.exit_code, 0, "{cmd}: {:?}", out.findings);
        let [warning] = out.findings.as_slice() else {
            panic!("{cmd} expected one omitted purpose, got {:?}", out.findings);
        };
        assert_eq!(warning.id, "check.warning");
        assert_eq!(warning.actual.as_deref(), Some(microphone));
        assert!(warning.message.contains(microphone));
        assert!(warning.message.contains("Info.plist"));
    }
    assert_eq!(run("exact check ios --strict", files).0.exit_code, 1);
    assert!(run("exact check", files).0.findings.is_empty());

    let mut unused = files.to_vec();
    unused[0].1 = b"component App:\n  view:\n    text \"Items\"\n";
    let (out, _) = run("exact check ios", &unused);
    assert_eq!(out.findings.len(), 3, "{:?}", out.findings);
    assert!(finding(&out, "apple.permissions.NSCameraUsageDescription").is_some());
    let location = "apple.permissions.NSLocationWhenInUseUsageDescription";
    assert!(finding(&out, location).is_some());
    assert!(finding(&out, microphone).is_some());
}

#[cfg(target_os = "macos")]
#[test]
fn an_app_that_no_prebuilt_host_runs_is_told_the_command_that_does() {
    let source = br#"use allowed from "local/where"
component App:
  mutation answer as shape bool
  action locate:
    send answer = allowed()
  view:
    column wakelock="screen":
      button "Locate" press=locate
"#;
    let files: super::Files = &[
        ("app.contract", source),
        (
            "app.json",
            br#"{"app": {"id": "com.example.map", "name": "Map"}, "packages": ["local/where"]}"#,
        ),
        (
            "modules/where/module.contract",
            b"module:\n  async allowed() -> bool\n",
        ),
        ("modules/where/ios/Where.swift", b""),
    ];
    let (out, _) = run("exact check ios", files);
    let warning = finding(&out, "modules").unwrap();
    assert!(warning.message.contains("Omit `wakelock`"), "{warning:?}");
    let commands: Vec<_> = warning.fixes.iter().map(|fix| format!("{fix:?}")).collect();
    let [fix] = &commands[..] else {
        panic!("{commands:?}");
    };
    assert!(fix.contains(r#"["exact", "dev", "ios"]"#), "{fix}");
}

#[test]
fn stateless_fetch_grant_is_one_warning_for_checks_and_mobile_builds() {
    let contract = b"component App:\n  resource answer = probe() as shape string else empty()\n  view:\n    text answer\n";
    let entry = br#"export function probe() { return typeof fetch; }
export const grants = "net.fetch https://api.example.test";"#;
    let files: super::Files = &[("app.contract", contract), ("app.ts", entry)];
    for cmd in [
        "exact check",
        "exact check ios",
        "exact check android",
        "exact build ios --plan",
        "exact build android --plan",
    ] {
        let out = with_android_driver(run(cmd, files).0);
        assert_eq!(out.exit_code, 0, "{cmd}: {:?}", out.findings);
        let skipped =
            cmd.starts_with("exact check") && exact_js_ts_build::Tools::resolve().is_err();
        assert_eq!(
            finding(&out, "contract-ts-tools-missing").is_some(),
            skipped
        );
        assert_eq!(
            out.findings.len(),
            1 + usize::from(skipped),
            "{cmd}: {:?}",
            out.findings
        );
        assert!(out.findings.iter().all(|d| d.id == "check.warning"));
        assert_eq!(
            finding_sites(&out, "[grant-stateless-fetch]"),
            [("app.ts", 2)]
        );
    }
    let (strict, _) = run("exact build ios --plan --strict", files);
    assert_eq!(strict.exit_code, 1);
    assert_eq!(strict.findings[0].id, "check.warning");
    let plain = b"component App:\n  view:\n    text \"Ready\"\n";
    let (out, _) = run("exact check ios", &[("app.contract", plain), files[1]]);
    assert!(out.findings.is_empty(), "{:?}", out.findings);
}

#[test]
fn notifications_are_linked_on_standalone_apple_hosts_and_web() {
    let entry = br#"use scheduleLocal from "@exact/notifications"
component App:
  action remind:
    scheduleLocal(id="review", title="Read", body="Chapter 3", requestPermission=true)
  view:
    button "Notify" press=remind
"#;
    let manifest = br#"{
      "app": {"id": "dev.exact.sample", "name": "Sample"},
      "packages": ["@exact/notifications"],
      "grants": ["notifications.deliver"]
    }"#;
    for op in ["exact check ios", "exact check macos", "exact check web"] {
        let (out, _) = run(op, &[("app.json", manifest), ("app.contract", entry)]);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
}

#[test]
fn notification_permission_is_scoped_to_the_authored_case() {
    let manifest = br#"{"app":{"id":"dev.exact.read","name":"Read"},"packages":["@exact/notifications"],"grants":["notifications.deliver"]}"#;
    let entry = br#"use scheduleLocal from "@exact/notifications"
component App:
  action remind:
    scheduleLocal(id="review", title="Read", body="Chapter 3", requestPermission=true)
  view:
    button "Notify" press=remind testId="notify"
"#;
    let tests = br#"test "approved":
  prefer permission.notifications granted
  tap "notify"
  expect no failures
test "blocked":
  prefer permission.notifications denied
  tap "notify"
  expect no failures
test "absent":
  tap "notify"
  expect no failures
"#;
    let (out, _) = run(
        "exact test",
        &[
            ("app.json", manifest),
            ("app.contract", entry),
            ("app.test.contract", tests),
        ],
    );
    let rows = out.result["tests"].as_array().unwrap();
    assert_eq!(rows.len(), 3, "{:?}", out.findings);
    assert_eq!(rows[0]["failures"], serde_json::json!([]), "{rows:?}");
    assert!(
        rows[1]["failures"].to_string().contains("PermissionDenied"),
        "{rows:?}"
    );
    assert!(
        !rows[2]["failures"].as_array().unwrap().is_empty(),
        "{rows:?}"
    );
}

#[test]
fn a_refused_permission_fails_the_number_on_the_icon_but_not_its_removal() {
    let manifest = br#"{"app":{"id":"dev.exact.read","name":"Read"},"packages":["@exact/notifications"],"grants":["notifications.deliver"]}"#;
    let entry = br#"use setAppBadge, clearAppBadge from "@exact/notifications"
component App:
  action show:
    setAppBadge(count=3)
  action clear:
    clearAppBadge()
  view:
    row:
      button "Show" press=show testId="show"
      button "Clear" press=clear testId="clear"
"#;
    let tests = br#"test "approved":
  prefer permission.notifications granted
  tap "show"
  tap "clear"
  expect no failures
test "cleared":
  prefer permission.notifications denied
  tap "clear"
  expect no failures
test "blocked":
  prefer permission.notifications denied
  tap "show"
  expect no failures
"#;
    let (out, _) = run(
        "exact test",
        &[
            ("app.json", manifest),
            ("app.contract", entry),
            ("app.test.contract", tests),
        ],
    );
    let rows = out.result["tests"].as_array().unwrap();
    assert_eq!(rows.len(), 3, "{:?}", out.findings);
    for row in &rows[..2] {
        assert_eq!(row["failures"], serde_json::json!([]), "{rows:?}");
    }
    let refused = rows[2]["failures"].to_string();
    assert!(refused.contains("PermissionDenied"), "{rows:?}");
}

#[test]
fn scroll_behavior_refusals_name_the_declaration_and_repair() {
    let source = r#"component App:
  view:
    scroll height=100 scroll-behavior="smooth":
      text "Today"
"#;
    for host in ["macos", "android"] {
        let (report, _) = run(
            &format!("exact check {host}"),
            &[("app.contract", source.as_bytes())],
        );
        let error = finding(&report, "style.scroll_behavior").unwrap();
        let range = error.range.as_ref().unwrap();
        assert_eq!(&source[range.start..range.end], "scroll-behavior");
        assert!(error
            .expected
            .as_deref()
            .unwrap()
            .contains("Omit `scroll-behavior`"));
    }
}

#[test]
fn source_link_returns_a_browser_result_on_supported_hosts() {
    let entry =
        include_bytes!("../../../modules/packages/in-app-browser/tests/reader/app.contract");
    let manifest = include_bytes!("../../../modules/packages/in-app-browser/tests/reader/app.json");
    let files = [("app.json", &manifest[..]), ("app.contract", &entry[..])];
    for op in [
        "exact check ios",
        "exact check android",
        "exact check macos",
        "exact check web",
    ] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    let tests =
        include_bytes!("../../../modules/packages/in-app-browser/tests/reader/app.test.contract");
    let (out, _) = run(
        "exact test",
        &[files[0], files[1], ("app.test.contract", tests)],
    );
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    let (out, _) = run("exact check linux", &files);
    assert!(
        finding(&out, "[contract-module-target-unsupported]").is_some(),
        "{:?}",
        out.findings
    );
    let collection = String::from_utf8_lossy(entry).replace(
        "component App:",
        "type Note = { id: string, title: string }
collection notes: Note key id origin:
  order (title desc)
component App:",
    ) + "      list virtualized=true height=384 estimated-item-height=48:
        for n in notes:
          text n.title
";
    let drawn = |key: &str, drawer: &str| {
        let mut drawn: serde_json::Value = serde_json::from_slice(manifest).unwrap();
        drawn[key] = serde_json::json!({"world": drawer});
        (key.to_owned(), drawn.to_string())
    };
    let drawn = [
        drawn("worlds", "exact-game-plant-life"),
        drawn("surfaces", "meter_view::Meter"),
    ];
    let canvas = format!(
        "{}      canvas surface=world() width=40 height=32\n",
        String::from_utf8_lossy(entry)
    );
    fn refuse(command: &str, inputs: super::Files<'_>, reason: &str) {
        let (out, _) = run(command, inputs);
        let mut errors = out
            .findings
            .iter()
            .filter(|d| d.message.contains("openBrowser"));
        let error = errors
            .next()
            .unwrap_or_else(|| panic!("{command}: {:?}", out.findings));
        assert!(
            error.message.contains(reason) && errors.next().is_none(),
            "{command}: {:?}",
            out.findings
        );
        assert_ne!(out.exit_code, 0);
    }
    for host in ["android", "ios", "macos"] {
        for command in [
            format!("exact check {host}"),
            format!("exact build {host} --plan"),
        ] {
            refuse(
                &command,
                &[files[0], ("app.contract", collection.as_bytes())],
                "collections",
            );
            if host == "android" {
                refuse(&format!("{command} --host-pack stage"), &files, "host pack");
            } else {
                for (key, manifest) in &drawn {
                    let (out, _) = run(
                        &command,
                        &[
                            ("app.json", manifest.as_bytes()),
                            ("app.contract", canvas.as_bytes()),
                        ],
                    );
                    assert_eq!(out.exit_code, 0, "{command} {key}: {:?}", out.findings);
                    if command.starts_with("exact build ios") {
                        assert_eq!(out.result["state"], "prepared");
                    }
                }
            }
        }
    }
    let bare = String::from_utf8_lossy(entry).replace("send reader = ", "");
    let invalid = [files[0], ("app.contract", bare.as_bytes())];
    for command in [
        "exact build macos --dmg",
        "exact build android --host-pack stage --sdk simulator",
        "exact build android --host-pack stage --release --plan",
        "exact build ios --profile play",
        "exact build ios --store-input bad",
    ] {
        let (out, _) = run(command, &invalid);
        assert_eq!(out.exit_code, 2, "{command}: {:?}", out.findings);
    }
    let (out, _) = run("exact check web", &invalid);
    assert!(finding(&out, "[contract-module-kind]")
        .unwrap()
        .message
        .contains("send"));

    for text in ["missingName", "\"Ready\""] {
        let source = format!("component App:\n  view:\n    text {text}\n");
        let unused = [files[0], ("app.contract", source.as_bytes())];
        let (out, _) = run("exact build ios --sdk device", &unused);
        assert_eq!(out.findings[0].id, "build.signing-unavailable");
        if !cfg!(windows) {
            let (out, _) = run("exact build android --host-pack stage", &unused);
            assert_eq!(out.exit_code, 2, "{:?}", out.findings);
            assert!(out.findings[0].message.contains("Windows"));
        }
    }
}

#[test]
fn contacts_answer_on_supported_hosts_without_a_permission() {
    let entry = include_str!("../../../modules/packages/contacts/tests/invite/app.contract");
    let manifest = include_str!("../../../modules/packages/contacts/tests/invite/app.json");
    let tests = include_bytes!("../../../modules/packages/contacts/tests/invite/app.test.contract");
    let files = [
        ("app.json", manifest.as_bytes()),
        ("app.contract", entry.as_bytes()),
        ("app.test.contract", &tests[..]),
    ];
    for op in [
        "exact check ios",
        "exact check android",
        "exact check web",
        "exact test",
    ] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    for host in ["macos", "linux", "windows"] {
        let (out, _) = run(&format!("exact check {host}"), &files);
        let refusal = finding(&out, "[contract-module-target-unsupported]");
        assert!(refusal.is_some(), "{host}: {:?}", out.findings);
    }
    // `exact check` does not take tvOS.
    let app = concat!(
        env!("CARGO_MANIFEST_DIR"),
        "/../modules/packages/contacts/tests/invite"
    );
    let errors = contract::preflight(std::path::Path::new(app), Some("tvos")).unwrap_err();
    assert!(
        errors.iter().any(|e| e.remedy.contains("selectContacts")),
        "{errors:?}"
    );
    let unknown = entry.replace(r#"["email"]"#, r#"["phone"]"#);
    let (out, _) = run(
        "exact check ios",
        &[files[0], ("app.contract", unknown.as_bytes())],
    );
    assert!(finding(&out, "[type-argument]").is_some());

    let with = |rest: &str| {
        let manifest = manifest.replace(r#"["@exact/contacts"]"#, rest);
        run(
            "exact check android",
            &[("app.json", manifest.as_bytes()), files[1]],
        )
        .0
    };
    let refuses = |out: &exact_op::Envelope| {
        let mut findings = out.findings.iter();
        findings.any(|f| format!("{f:?}").contains("needs no permission"))
    };
    let reads = r#""permissions": {"android.permission.READ_CONTACTS": "Invites friends."}"#;
    for asked in [
        r#""grants": ["contacts.pick"]"#,
        r#""grants": ["device.contacts"]"#,
        r#""apple": {"permissions": {"NSContactsUsageDescription": "Invites friends."}}"#,
        reads,
    ] {
        let out = with(&format!(r#"["@exact/contacts"], {asked}"#));
        assert!(refuses(&out), "{asked}: {:?}", out.findings);
    }
    // The app's own module can read the address book.
    let out = with(&format!(r#"["@exact/contacts", "local/book"], {reads}"#));
    assert!(!refuses(&out), "{:?}", out.findings);
}

#[test]
fn a_dictionary_check_follows_the_word_and_a_look_up_waits_for_a_press() {
    let entry = include_str!("../../../modules/packages/dictionary/tests/reader/app.contract");
    let manifest = include_bytes!("../../../modules/packages/dictionary/tests/reader/app.json");
    let tests =
        include_bytes!("../../../modules/packages/dictionary/tests/reader/app.test.contract");
    let files = [
        ("app.json", &manifest[..]),
        ("app.contract", entry.as_bytes()),
        ("app.test.contract", &tests[..]),
    ];
    for op in ["exact check ios", "exact check macos", "exact test"] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    let shown = entry.replace("= hasDefinition(", "= lookUp(");
    let (out, _) = run(
        "exact check ios",
        &[files[0], ("app.contract", shown.as_bytes())],
    );
    let refusal = finding(&out, "[contract-module-kind]").unwrap();
    assert!(refusal.message.contains("send m = lookUp"), "{refusal:?}");
    let sent = entry
        .replace(
            "resource known = hasDefinition(term=word) as",
            "mutation known as",
        )
        .replace(
            "    word = next\n",
            "    word = next\n    send known = hasDefinition(term=next)\n",
        );
    let (out, _) = run(
        "exact check ios",
        &[files[0], ("app.contract", sent.as_bytes())],
    );
    let refusal = finding(&out, "[contract-module-kind]").unwrap();
    assert!(
        refusal.message.contains("resource r = hasDefinition"),
        "{refusal:?}"
    );
}

#[test]
fn location_answers_on_supported_hosts() {
    let entry = include_bytes!("../../../modules/packages/location/tests/nearby/app.contract");
    let manifest = include_bytes!("../../../modules/packages/location/tests/nearby/app.json");
    let tests = include_bytes!("../../../modules/packages/location/tests/nearby/app.test.contract");
    let files = [
        ("app.json", &manifest[..]),
        ("app.contract", &entry[..]),
        ("app.test.contract", &tests[..]),
    ];
    for op in [
        "exact check ios",
        "exact check android",
        "exact check web",
        "exact test",
    ] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    for host in ["macos", "linux"] {
        let (out, _) = run(&format!("exact check {host}"), &files);
        let refusal = finding(&out, "[contract-module-target-unsupported]");
        assert!(refusal.is_some(), "{host}: {:?}", out.findings);
    }
    let silent = String::from_utf8_lossy(manifest).replace(
        "NSLocationWhenInUseUsageDescription",
        "NSCameraUsageDescription",
    );
    let (out, _) = run(
        "exact check ios",
        &[("app.json", silent.as_bytes()), files[1]],
    );
    assert!(
        finding(&out, "[manifest-usage-description-missing]").is_some(),
        "{:?}",
        out.findings
    );
}

#[test]
fn a_photo_is_found_by_its_time_on_phones() {
    let entry = include_bytes!("../../../modules/packages/photos/tests/find/app.contract");
    let manifest = include_bytes!("../../../modules/packages/photos/tests/find/app.json");
    let tests = include_bytes!("../../../modules/packages/photos/tests/find/app.test.contract");
    let files = [
        ("app.json", &manifest[..]),
        ("app.contract", &entry[..]),
        ("app.test.contract", &tests[..]),
    ];
    for op in ["exact check ios", "exact check android", "exact test"] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    for host in ["macos", "linux", "windows"] {
        let (out, _) = run(&format!("exact check {host}"), &files);
        let refusal = finding(&out, "[contract-module-target-unsupported]");
        assert!(refusal.is_some(), "{host}: {:?}", out.findings);
    }
}

pub(super) const ACCOUNT: Files = &[
    (
        "app.json",
        include_bytes!("../../../modules/packages/passkeys/tests/account/app.json"),
    ),
    (
        "app.contract",
        include_bytes!("../../../modules/packages/passkeys/tests/account/app.contract"),
    ),
    (
        "app.test.contract",
        include_bytes!("../../../modules/packages/passkeys/tests/account/app.test.contract"),
    ),
];

#[path = "ios/passkeys.rs"]
mod passkeys;

#[test]
fn local_auth_answers_on_supported_hosts() {
    let entry = include_bytes!("../../../modules/packages/local-auth/tests/unlock/app.contract");
    let manifest = include_bytes!("../../../modules/packages/local-auth/tests/unlock/app.json");
    let tests =
        include_bytes!("../../../modules/packages/local-auth/tests/unlock/app.test.contract");
    let files = [
        ("app.json", &manifest[..]),
        ("app.contract", &entry[..]),
        ("app.test.contract", &tests[..]),
    ];
    // Hides what it showed when the person leaves. The next prompt waits for a press.
    let relock = [
        ("app.json", &manifest[..]),
        (
            "app.contract",
            include_bytes!("../../../modules/packages/local-auth/tests/relock/app.contract"),
        ),
        (
            "app.test.contract",
            include_bytes!("../../../modules/packages/local-auth/tests/relock/app.test.contract"),
        ),
    ];
    for app in [files, relock] {
        for op in [
            "exact check ios",
            "exact check android",
            "exact check macos",
            "exact test",
        ] {
            let (out, _) = run(op, &app);
            assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
        }
    }
    for host in ["web", "linux", "windows"] {
        let (out, _) = run(&format!("exact check {host}"), &files);
        let id = "contract-module-target-unsupported";
        // The web names the finding itself; the other hosts report the compiler's.
        let refused =
            out.findings.iter().any(|f| f.id == id) || finding(&out, &format!("[{id}]")).is_some();
        assert!(refused, "{host}: {:?}", out.findings);
    }
    // Touch ID needs no explanation.
    let silent = String::from_utf8_lossy(manifest)
        .replace("NSFaceIDUsageDescription", "NSCameraUsageDescription");
    let (out, _) = run(
        "exact check macos",
        &[("app.json", silent.as_bytes()), files[1]],
    );
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    for (host, from, to, code) in [
        ("ios", r#"["local-auth"]"#, "[]", "manifest-grant-missing"),
        (
            "ios",
            "NSFaceIDUsageDescription",
            "NSCameraUsageDescription",
            "manifest-usage-description-missing",
        ),
        (
            "android",
            "android.permission.USE_BIOMETRIC",
            "android.permission.CAMERA",
            "manifest-android-permission-missing",
        ),
    ] {
        let lacking = String::from_utf8_lossy(manifest).replace(from, to);
        let (out, _) = run(
            &format!("exact check {host}"),
            &[("app.json", lacking.as_bytes()), files[1]],
        );
        assert!(
            finding(&out, &format!("[{code}]")).is_some(),
            "{host} {code}: {:?}",
            out.findings
        );
    }
}

#[test]
fn linux_formats_markdown_in_a_plain_and_a_collection_app() {
    let source = r#"component App:
  action apply:
    format("draft", "bold")
  view:
    column wakelock="screen":
      textarea id="draft" aria-label="Draft" markup="markdown"
      button "Bold" press=apply
"#;
    let manifest = br#"{"app":{"id":"dev.exact.editor","name":"Editor"}}"#;
    let check = |app: &str| {
        let files = [
            ("app.contract", app.as_bytes()),
            ("app.json", &manifest[..]),
        ];
        run("exact check linux", &files).0
    };
    let out = check(source);
    assert_eq!(finding_sites(&out, "prop.wakelock"), [("app.contract", 5)]);
    assert_eq!(out.findings.len(), 1, "{:?}", out.findings);

    let origin = include_str!("../../../contract/corpus/origin-collection.contract")
        .replace("    draft = v", r#"    format("draft", "moveBlockUp")"#);
    let out = check(&origin);
    assert!(out.findings.is_empty(), "{:?}", out.findings);
}
