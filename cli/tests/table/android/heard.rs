//! Events and calls that only some hosts have, and what `exact check` says on the others.
use super::{finding, finding_sites, run, run_app};

#[test]
fn the_web_and_android_hear_a_pinch_and_the_other_hosts_name_it() {
    let check = |host: &str, gesture: &str| {
        let source = format!(
            r#"component App:
  state size = 1
  action zooming(scale: number, x: number, y: number):
    size = scale
  action settled(scale: number, x: number, y: number):
    size = 1
  view:
    list height=200 {gesture} pinch=zooming pinchrelease=settled:
      for name in ["A", "B"] key=name:
        text `${{name}} ${{size}}`
"#
        );
        run(
            &format!("exact check {host}"),
            &[
                (
                    "app.json",
                    br#"{"app":{"id":"example.photos","name":"Photos"}}"#,
                ),
                ("app.contract", source.as_bytes()),
            ],
        )
        .0
    };
    for host in ["web", "android"] {
        let out = check(host, r#"gesture="pinch(min-delta=0.05)""#);
        assert!(out.findings.is_empty(), "{host}: {:?}", out.findings);
    }
    for host in ["ios", "macos", "linux"] {
        let out = check(host, r#"gesture="pinch(min-delta=0.05)""#);
        for event in ["handlers.event.pinch", "handlers.event.pinchrelease"] {
            let hint = finding(&out, event)
                .unwrap_or_else(|| panic!("{host}: {:?}", out.findings))
                .expected
                .as_deref()
                .unwrap();
            assert!(hint.contains("buttons"), "{hint}");
        }
    }
    for gesture in ["", r#"gesture="tap(taps=2)""#] {
        let out = check("web", gesture);
        let named = |f: &&exact_diag::Diagnostic| f.message.contains("[lower-gesture-handler]");
        assert_eq!(
            out.findings.iter().filter(named).count(),
            2,
            "{:?}",
            out.findings
        );
    }
}

#[test]
fn the_web_and_android_hear_a_snap_change_and_the_other_hosts_name_it() {
    let check = |host: &str, container: &str| {
        let source = format!(
            r#"component App:
  state current = ""
  action settled(e: SnapEvent):
    current = e.snapTargetInline?.id ?? ""
  view:
    column:
      text current
      {container} width="15rem" height=120 overflow-x="scroll" overflow-y="hidden" scroll-snap-type="x mandatory" scrollsnapchange=settled:
        row gap=12:
          for name in ["A", "B"] key=name:
            column id=name width="9rem" flex-shrink=0 scroll-snap-align="center":
              text name
"#
        );
        run(
            &format!("exact check {host}"),
            &[
                (
                    "app.json",
                    br#"{"app":{"id":"example.shelf","name":"Shelf"}}"#,
                ),
                ("app.contract", source.as_bytes()),
            ],
        )
        .0
    };
    for host in ["web", "android"] {
        let out = check(host, "scroll");
        assert!(out.findings.is_empty(), "{host}: {:?}", out.findings);
    }
    for host in ["ios", "macos", "linux"] {
        let out = check(host, "scroll");
        let hint = finding(&out, "handlers.event.scrollsnapchange")
            .unwrap_or_else(|| panic!("{host}: {:?}", out.findings))
            .expected
            .as_deref()
            .unwrap();
        assert!(
            hint.contains("`scrollend`") && hint.contains("web and Android"),
            "{hint}"
        );
    }
    let column = check("android", "column");
    assert!(
        column
            .findings
            .iter()
            .any(|f| f.message.contains("[lower-attr-tag]")),
        "{:?}",
        column.findings
    );
}

#[test]
fn the_web_and_android_report_the_rows_that_show_and_the_other_hosts_name_what_they_have() {
    let source = br#"type Port = { visibleKeys: string[] }
type Seen = { scroll: Port? }
component App:
  state words = ["A", "B"]
  resource seen = exactGeometry("words", threshold=0.5) as shape Seen
  view:
    column:
      text (seen.scroll == none ? "none" : "rows") testId="seen"
      list id="words" virtualized=true height=120 estimated-item-height=40:
        for word in words key=word:
          text word
"#;
    let check = |host: &str| {
        let app = br#"{"app":{"id":"example.words","name":"Words"}}"#;
        run(
            &format!("exact check {host}"),
            &[("app.json", app), ("app.contract", source)],
        )
        .0
    };
    for host in ["web", "android"] {
        let out = check(host);
        assert!(out.findings.is_empty(), "{host}: {:?}", out.findings);
    }
    for host in ["ios", "macos", "linux"] {
        let out = check(host);
        let key = "resource.exactGeometry.visibleKeys";
        assert_eq!(finding_sites(&out, key), [("app.contract", 5)], "{host}");
        let hint = finding(&out, key).unwrap().expected.as_deref().unwrap();
        assert!(
            hint.contains("web and Android")
                && hint.contains("`intersect`")
                && hint.contains("`firstVisibleKey`"),
            "{hint}"
        );
    }
    let out = run(
        "exact test app.test.contract",
        &[
            ("app.contract", source),
            (
                "app.test.contract",
                b"test \"No layout\":\n  expect text \"seen\" == \"none\"\n",
            ),
        ],
    )
    .0;
    assert!(out.findings.is_empty(), "{:?}", out.findings);
}

#[test]
fn only_android_answers_what_an_element_asks_of_the_window() {
    let app = |inside: &str| {
        format!(
            r#"type Page = {{ platform: string }}
component App:
  resource page = exactPage() as shape Page
  view:
    column:
      text "4111"{inside}
"#
        )
    };
    for (request, name) in [
        ("screencapture=\"none\"", "`screencapture`"),
        ("screenbrightness=1", "`screenbrightness`"),
    ] {
        let everywhere = app(&format!(" {request}"));
        let android = app(&format!(
            "\n      if page.platform == \"android\":\n        column {request}"
        ));
        for host in ["web", "android", "ios", "macos", "linux", "windows"] {
            let check = |source: &str| {
                let app = include_bytes!("../../../../apps/hello/app.json");
                let files: &[(&str, &[u8])] =
                    &[("app.contract", source.as_bytes()), ("app.json", app)];
                run(&format!("exact check {host}"), files).0
            };
            let report = check(&everywhere);
            let refused = host != "android";
            assert_eq!(report.exit_code, i32::from(refused), "{host} {report:?}");
            let named = report.findings.iter().any(|d| {
                d.message.contains(name)
                    && d.message.contains(r#"`if page.platform == "android":`"#)
            });
            assert_eq!(named, refused, "{host} {report:?}");
            let report = check(&android);
            assert_eq!(report.exit_code, 0, "{host} {report:?}");
        }
    }
}

#[test]
fn only_android_wraps_an_input() {
    let app = br#"component App:
  state address = ""
  state applied = ""
  action apply:
    applied = address
  view:
    column:
      input bind=address -exact-text-axis="vertical" field-sizing="content" width="100%" max-height="5rem" enterkeyhint="done" submit=apply aria-label="Address"
      text applied
"#;
    for host in ["web", "android", "ios", "macos", "linux", "windows"] {
        let (report, _) = run(
            &format!("exact check {host}"),
            &[
                ("app.contract", app),
                (
                    "app.json",
                    include_bytes!("../../../../apps/hello/app.json"),
                ),
            ],
        );
        assert_eq!(
            report.exit_code,
            i32::from(host != "android"),
            "{host} {report:?}"
        );
        let named = report.findings.iter().any(|d| {
            let message = d.message.to_lowercase();
            (message.contains("exact-text-axis") || message.contains("textaxis"))
                && message.contains("overflow-wrap=\"break-word\"")
        });
        assert_eq!(named, host != "android", "{host} {report:?}");
    }
}

#[test]
fn scroll_drag_listeners_match_each_native_host() {
    let app = |container: &str| {
        format!(
            "component App:\n  state held = false\n  action drag:\n    held = true\n  view:\n    {container} height=300 scrolldragstart=drag scrolldragend=drag:\n      text \"Harbor\"\n"
        )
    };
    let list = app("list");
    let check = |host: &str, source: &str| {
        run(
            &format!("exact check {host}"),
            &[
                (
                    "app.json",
                    br#"{"app":{"id":"example.drags","name":"Drags"}}"#,
                ),
                ("app.contract", source.as_bytes()),
            ],
        )
        .0
    };
    for host in ["android", "ios", "macos"] {
        for source in [
            &list,
            &list.replace(" scrolldragend=drag", ""),
            &app("scroll"),
            &list.replace(" scrolldragstart=drag", ""),
        ] {
            let report = check(host, source);
            assert!(report.findings.is_empty(), "{host}: {:?}", report.findings);
        }
    }
    let column = check("android", &app("column"));
    for event in ["scrolldragstart", "scrolldragend"] {
        assert!(
            finding(&column, &format!("handlers.{event}-target")).is_some(),
            "{:?}",
            column.findings
        );
    }
    let (start, end) = (
        "handlers.event.scrolldragstart",
        "handlers.event.scrolldragend",
    );
    let out = check("linux", &list);
    for key in [start, end] {
        let hint = finding(&out, key).unwrap().expected.as_deref().unwrap();
        assert!(
            hint.contains("`scrollend`") && hint.contains("Android"),
            "{hint}"
        );
    }
    let web = check("web", &list);
    let text = format!("{:?}", web.findings);
    assert!(
        text.contains("`scrolldragstart`") && text.contains("Only Android"),
        "{text}"
    );
}

#[test]
fn linux_check_accepts_a_stopped_key_and_no_stopped_press() {
    for (handler, code) in [("keydown", 0), ("press", 1)] {
        let source = format!(
            r#"component App:
  state last = ""
  action stop:
    last = "x"
    stopPropagation()
  view:
    column:
      button "Go" {handler}=stop
      text last
"#
        );
        let source = match handler {
            "keydown" => source.replace("action stop:", "action stop(key: string):"),
            _ => source,
        };
        let out = run_app("exact check linux", &source);
        assert_eq!(out.exit_code, code, "{handler}: {:?}", out.findings);
    }
}

/// Both phones accept the camera options. Only iOS can silence the microphone.
#[test]
fn each_host_refuses_the_video_calls_and_options_that_it_lacks() {
    let clip = include_str!("../../../../modules/packages/media/tests/clip/app.contract");
    let config = include_str!("../../../../modules/packages/media/tests/clip/app.json").replace(
        r#""grants""#,
        r#""apple": {"permissions": {"NSCameraUsageDescription": "Records you.", "NSMicrophoneUsageDescription": "Hears you."}}, "grants""#,
    );
    let config = config.as_bytes();
    let check = |host: &str, entry: &str, found: &[&[&str]]| {
        crate::clipboard::refuses(&format!("exact check {host}"), config, entry, found);
    };
    check("android", clip, &[]);
    check("ios", clip, &[]);
    let (before, after) = clip.split_once("facingMode").unwrap();
    let plain = format!("{before}{}", &after[after.find(')').unwrap()..]);
    for host in ["android", "ios"] {
        check(host, &plain, &[]);
    }
    let muted = plain
        .replace("use start", "use setVideoRecordingMuted, start")
        .replace(
            "    startVideoRecording()",
            "    startVideoRecording()\n    setVideoRecordingMuted(muted=true)",
        );
    check("ios", &muted, &[]);
    check(
        "android",
        &muted,
        &[&[
            "`setVideoRecordingMuted`",
            "not available on `android` yet",
            "works on iOS",
        ]],
    );
    for host in ["web", "macos"] {
        check(
            host,
            clip,
            &[&["startVideoRecording and stopVideoRecording only in an iOS or Android app"]],
        );
    }
}
