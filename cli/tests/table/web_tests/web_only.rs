//! Styles that the web draws and the other hosts refuse by name.
use super::run;

/// `exact check <host>` over one app.
fn check(host: &str, app: &str) -> super::super::Envelope {
    let manifest = br#"{"app":{"id":"org.example.page","name":"Page"}}"#;
    run(
        &format!("exact check {host}"),
        &[("app.contract", app.as_bytes()), ("app.json", manifest)],
    )
    .0
}

#[test]
fn fixed_position_names_the_hosts_that_draw_it_and_stays_outside_virtual_rows() {
    let page = "component App:\n  view:\n    box position=\"fixed\" bottom=16 right=16 width=48 height=48\n";
    for host in ["web", "linux"] {
        let out = check(host, page);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
    for host in ["ios", "android", "macos", "windows"] {
        let out = check(host, page);
        assert_ne!(out.exit_code, 0, "{host}");
        assert!(
            out.findings.iter().any(|f| f
                .message
                .contains(r#"`position="fixed"` is drawn on the web and in Linux windows only"#)
                && f.message.contains("absolute")
                && f.range.is_some()),
            "{host}: {:?}",
            out.findings
        );
    }
    let choice = r#"component App:
  state pinned = false
  view:
    box position=(pinned ? "fixed" : "absolute") right=16
"#;
    let inactive = check("ios", choice);
    assert!(inactive.findings.iter().any(|f| f
        .message
        .contains("drawn on the web and in Linux windows only")));
    let list = r#"component App:
  view:
    list virtualized=true height=240:
      for i in range(100) key=i:
        column height=40:
          box position="fixed" top=0
"#;
    let guarded = r#"component App:
  state query = ""
  state pinned = "fixed"
  action search(s: string):
    query = s
  view:
    column:
      input aria-label="Search" value=query input=search
      list listStyle="none" virtualized=true height=240:
        for i in range(100) key=i:
          column height=40:
            box position=(query.isEmpty() ? pinned : "absolute") top=0
"#;
    let shared = r#"component App:
  view:
    list listStyle="none" virtualized=true height=240:
      for i in range(100) key=i:
        column height=40:
          Badge(label="First")
          Badge(label="Second")
          Badge(label="Third")
          Badge(label="Fourth")
          Badge(label="Fifth")
component Badge:
  props:
    label: string
  view:
    column:
      text label position="fixed" top=0
"#;
    assert_eq!(contract::compile(shared).unwrap().component_defs.len(), 1);
    let drawn = ["web", "linux"].map(|host| [list, guarded, shared].map(|source| (host, source)));
    for (host, source) in drawn.into_iter().flatten() {
        let out = check(host, source);
        assert_ne!(out.exit_code, 0, "{host}");
        assert!(
            out.findings
                .iter()
                .any(|f| f.message.contains("Put the fixed box outside the `list`")),
            "{:?}",
            out.findings
        );
    }
    let native = check("ios", guarded);
    assert!(
        native.findings.iter().any(|f| f
            .message
            .contains("drawn on the web and in Linux windows only")),
        "{:?}",
        native.findings
    );
    let open = r#"component App:
  state place: string = "absolute"
  action set(s: string):
    place = s
  view:
    column:
      box position=place
      input aria-label="Position" value=place input=set
"#;
    let out = check("ios", open);
    assert!(
        out.findings
            .iter()
            .any(|f| f.message.contains("style-binding.computed")),
        "{:?}",
        out.findings
    );
    assert!(out
        .findings
        .iter()
        .all(|f| !f.message.contains("layout.position.fixed")));
}

#[test]
fn the_advice_for_an_unbounded_page_scroller_works_on_every_host() {
    let page =
        |words: &str| format!("component App:\n  view:\n    scroll {words}:\n      text \"Row\"\n");
    let advice = "height=\"100dvh\"";
    for host in ["web", "ios", "android", "macos", "linux", "windows"] {
        for (words, is_page) in [
            ("document", true),
            ("document=true", true),
            ("document=false", false),
        ] {
            let out = check(host, &page(words));
            let names = |text: &str| out.findings.iter().any(|f| f.message.contains(text));
            assert_ne!(out.exit_code, 0, "{host} {words}");
            assert_eq!(names(advice), is_page, "{host} {words}: {:?}", out.findings);
            assert_eq!(names("max-height=400"), !is_page, "{host} {words}");
        }
        let out = check(host, &page(&format!("document {advice}")));
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}

#[test]
fn transform_lists_of_css_are_drawn_on_the_web_and_linux() {
    let sway = |rule: &str| {
        format!("fn lean(on: bool) -> string:\n  on ? \"skewX(5deg)\" : \"none\"\nkeyframes k:\n{rule}component App:\n  view:\n    box animation=\"k 1s\"\n")
    };
    for (list, named) in [
        (
            "component App:\n  view:\n    box transform=\"scaleY(2) skewX(5deg)\"\n".into(),
            "`skewX()` in `transform`",
        ),
        (
            "component App:\n  view:\n    box transform=\"scale(2) translate(10px)\"\n".into(),
            "this `transform` list",
        ),
        (
            "component App:\n  view:\n    box transform=\"none\" transition=\"transform 1s\"\n"
                .into(),
            "this `transform` list",
        ),
        (
            sway("  from transform=\"skewX(5deg)\"\n  to transform=\"none\"\n"),
            "`skewX()` in `transform`",
        ),
        (
            sway("  from transform=\"none\"\n  to transform=\"skewX(5deg)\"\n"),
            "`skewX()` in `transform`",
        ),
        (
            sway("  from transform=lean(true)\n").replace("animation=\"k 1s\"", "opacity=1"),
            "`skewX()` in `transform`",
        ),
        (sway("  to transform=\"none\"\n"), "this `transform` list"),
    ] {
        for host in ["web", "linux"] {
            let out = check(host, &list);
            assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        }
        for host in ["ios", "android", "macos", "windows"] {
            let out = check(host, &list);
            assert_ne!(out.exit_code, 0, "{host}: {list}");
            let refusal = format!("{named} is not drawn on `{host}`, only on the web and Linux");
            assert!(
                (out.findings.iter()).any(|f| f.message.contains(&refusal) && f.range.is_some()),
                "{host}: {list}{:?}",
                out.findings
            );
        }
    }
    // This one plays as the individual properties. Windows plays no keyframes.
    let rows = sway(
        "  from transform=\"translateY(8px) rotate(5deg) scale(2)\"\n  to transform=\"none\"\n",
    );
    for host in ["web", "ios", "android", "macos", "linux"] {
        let out = check(host, &rows);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}
