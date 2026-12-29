use super::{finding, run};

#[test]
fn phones_and_linux_hear_a_pointer_except_where_another_view_or_paragraph_takes_it() {
    let check = |host: &str, body: &str| {
        let source = format!(
            "component App:\n  state talking = false\n  action start(e: PointerEvent):\n    talking = e.buttons == 1\n  action tap:\n    talking = false\n  action discard(e: PointerEvent):\n    talking = false\n  view:\n    column:\n      {body}\n"
        );
        run(
            &format!("exact check {host}"),
            &[
                (
                    "app.json",
                    br#"{"app":{"id":"example.talk","name":"Talk"}}"#,
                ),
                ("app.contract", source.as_bytes()),
            ],
        )
        .0
    };
    let handlers = "pointerdown=start pointermove=start pointerup=discard pointercancel=discard";
    let talk = format!("button \"Talk\" {handlers}");
    let range = format!("input type=\"range\" aria-label=\"Level\" {handlers}");
    let text = format!("text \"Talk\" {handlers}");
    for host in ["web", "android", "ios", "linux"] {
        for body in [&talk, &range, &text] {
            let out = check(host, body);
            assert!(out.findings.is_empty(), "{host}: {:?}", out.findings);
        }
    }
    for host in ["ios", "android", "linux"] {
        for body in [
            "input aria-label=\"Name\" pointerdown=start",
            "iframe src=\"https://example.test\" title=\"Page\" height=100 pointerup=discard",
            "text:\n        text \"Hold \"\n        text \"this\" pointermove=start",
        ] {
            let out = check(host, body);
            // The Linux check of an `iframe` names each handler that it lacks.
            if host == "linux" && body.starts_with("iframe") {
                assert!(
                    out.findings
                        .iter()
                        .any(|f| f.message.contains("`pointerup=`")),
                    "{:?}",
                    out.findings
                );
                continue;
            }
            let found = finding(&out, "handlers.pointer-source")
                .unwrap_or_else(|| panic!("{body}: {:?}", out.findings));
            let hint = found.expected.as_deref().unwrap();
            assert!(hint.contains("on the outer `text`"), "{hint}");
            assert!(found.range.is_some(), "{body}");
        }
    }
    // GTK gives a button the pointer over what it shows.
    for (outer, refused) in [("button press=tap", true), ("column", false)] {
        let body = format!("{outer}:\n        box pointermove=start:\n          text \"Hold\"");
        let out = check("linux", &body);
        let found = finding(&out, "handlers.pointer-target");
        assert_eq!(found.is_some(), refused, "{body}: {:?}", out.findings);
    }
}

#[test]
fn gesture_handlers_need_a_recognizer_on_the_same_element() {
    let check = |host: &str, body: &str| {
        let source = format!(
            "component App:\n  state n = 0\n  action go:\n    n = n + 1\n  view:\n    column:\n      {body}\n"
        );
        run(
            &format!("exact check {host}"),
            &[("app.contract", source.as_bytes())],
        )
        .0
    };
    let bare = "box dblclick=go longpress=go swipeleft=go swiperight=go";
    for host in ["macos", "android", "linux"] {
        let out = check(host, &format!("box gesture=\"swipe(both)\"\n      {bare}"));
        for event in ["dblclick", "longpress", "swipeleft", "swiperight"] {
            let refusal = finding(&out, &format!("handlers.gesture.{event}"));
            if host == "macos" && event == "dblclick" {
                assert!(refusal.is_none());
                continue;
            }
            let refusal = refusal.unwrap_or_else(|| panic!("{host} {event}: {:?}", out.findings));
            assert!(refusal.range.is_some());
            assert!(refusal.expected.as_deref().unwrap().contains("gesture="));
        }
        let (tap, hold) = if host == "linux" {
            (
                "photo-transform; tap(taps=2); simultaneous(0, 1)",
                "long-press(duration=0.35); pan; sequence(0, 1)",
            )
        } else {
            ("tap(taps=2)", "long-press")
        };
        let body = format!(
            r#"box gesture="swipe(both)" swipeleft=go swiperight=go
      box gesture="{tap}" dblclick=go
      box gesture="{hold}" longpress=go"#
        );
        let out = check(host, &body);
        assert!(out.findings.is_empty(), "{host}: {:?}", out.findings);
    }
}
