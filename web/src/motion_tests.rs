use crate::{build_unmeasured, regressions_tests::fixture};
use std::fs;

const EXIT: &str = "-exact-exit-animation";
const LAYOUT: &str = "-exact-layout-transition";

fn compare_pages(name: &str, value: &str, counts: (usize, usize)) {
    let live = r#"component App:
  state shown = true
  action toggle:
    shown = !shown
  view:
    column:
      button "Toggle" press=toggle
      if shown:
        text "First" height=32@exit
      text "Row" height=32@layout"#;
    let literal = "component App:\n  view:\n    text \"Row\" height=32";
    let publish = |body: &str, expected: Option<(usize, usize)>| {
        let source = format!("keyframes leave:\n  to opacity=0\n{body}\n");
        let (_dir, mut request) = fixture(&source);
        request.development = false;
        let page = crate::prepare(&request).unwrap();
        let check = crate::check_source(&request.app.join("app.contract"), &source);
        for findings in [check, page.warnings] {
            if let Some((exits, layouts)) = expected {
                assert_eq!(findings.len(), 1, "{findings:?}");
                let note = &findings[0];
                assert_eq!(note.id, "web.motion-ignored");
                assert!(
                    note.message.contains(&format!("{exits} {EXIT}")),
                    "{note:?}"
                );
                assert!(
                    note.message.contains(&format!("{layouts} {LAYOUT}")),
                    "{note:?}"
                );
            } else {
                assert!(findings.is_empty(), "{findings:?}");
            }
        }
        page.files
    };
    let plain = publish(literal, None);
    let commented =
        format!("{literal}\n    // {name}={value:?}\n    /- text \"Off\" {name}={value:?}");
    assert!(plain == publish(&commented, None));
    assert!(plain == publish(&format!("{literal} {name}={value:?}"), Some(counts)));

    let row = |declaration: &str| {
        live.replace("@exit", if name == EXIT { declaration } else { "" })
            .replace("@layout", if name == LAYOUT { declaration } else { "" })
    };
    let bound = format!(r#" {name}=(shown ? "{value}" : "none")"#);
    assert!(publish(&row(""), None) == publish(&row(&bound), Some(counts)));
}

#[test]
fn ignored_motion_exit_leaves_static_and_interactive_pages_unchanged() {
    compare_pages(EXIT, "leave 2s", (1, 0));
}

#[test]
fn ignored_motion_layout_leaves_static_and_interactive_pages_unchanged() {
    compare_pages(LAYOUT, "2s ease", (0, 1));
}

#[test]
fn ignored_motion_counts_declarations_in_the_checked_sources() {
    let source = r#"use Row from "./row.contract"
type Media = { prefersReducedMotion: bool }
fn motion(media: Media, glide: string) -> string = media.prefersReducedMotion ? "none" : glide
component App:
  resource media = exactViewport() as shape Media
  state shown = true
  derive glide = shown ? "1s ease" : "none"
  action toggle:
    shown = !shown
  view:
    column:
      button "Toggle" press=toggle
      if shown:
        text "First" -exact-layout-transition=motion(media, glide)
      Row(on=shown)
      Row(on=shown)
"#;
    let row = r#"keyframes leave:
  to opacity=0
style Slide:
  -exact-layout-transition="1s ease"
component Row(on: bool):
  view:
    column class=Slide:
      // -exact-exit-animation="leave 1s"
      /- text "Disabled" -exact-layout-transition="2s linear"
      text "-exact-layout-transition=" -exact-exit-animation=(on ? "leave 2s" : "none")
      text "Row" -exact-layout-transition=(on ? "300ms ease" : "none")
"#;
    let (_dir, mut request) = fixture(source);
    request.development = false;
    fs::write(request.app.join("row.contract"), row).unwrap();
    let check = crate::check_source(&request.app.join("app.contract"), source);
    let result = build_unmeasured(&request);
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    for findings in [check, result.findings] {
        assert_eq!(findings.len(), 1, "{findings:?}");
        let note = &findings[0];
        assert_eq!(note.id, "web.motion-ignored");
        assert_eq!(note.severity, exact_diag::Severity::Warning);
        for words in [
            "1 -exact-exit-animation",
            "3 -exact-layout-transition",
            "do not play on the web yet",
            "layout changes are immediate",
        ] {
            assert!(note.message.contains(words), "{note:?}");
        }
    }
}

fn refuses_motion(source: &str, name: &str) {
    let (_dir, mut request) = fixture(source);
    request.development = false;
    let check = crate::check_source(&request.app.join("app.contract"), source);
    let result = build_unmeasured(&request);
    assert_eq!(result.exit_code, 1, "{source} {:?}", result.findings);
    assert!(!request.out.exists());
    for findings in [check, result.findings] {
        let error = &findings[0];
        assert_eq!(error.severity, exact_diag::Severity::Error);
        assert!(error.message.contains(name), "{error:?}");
    }
}

fn rejects_invalid_motion(name: &str, bad: &str) {
    let constant = format!(
        r#"keyframes leave:
  to opacity=0
component App:
  view:
    text "Row" {name}="{bad}" + ""
"#
    );
    refuses_motion(&constant, name);
    for value in [
        format!(r#"(shown ? "none" : "{bad}")"#),
        "effect".into(),
        "motion(shown, effect)".into(),
        format!(r#"motion(shown, "{bad}")"#),
    ] {
        let source = format!(
            r#"keyframes leave:
  to opacity=0
fn motion(on: bool, value: string) -> string = on ? value : "none"
component App:
  state shown = true
  state effect = "none"
  action toggle:
    shown = !shown
    effect = "{bad}"
  view:
    column:
      button "Toggle" press=toggle
      if shown:
        text "Row" {name}={value}
"#
        );
        refuses_motion(&source, name);
    }
}

#[test]
fn ignored_motion_rejects_missing_exit_keyframes() {
    refuses_motion(
        r#"component App:
  view:
    text "Row" -exact-exit-animation="absent " + "1s"
"#,
        EXIT,
    );
}

#[test]
fn ignored_motion_rejects_endless_exits() {
    rejects_invalid_motion(EXIT, "leave 1s infinite");
}

#[test]
fn ignored_motion_rejects_invalid_layout_timing() {
    rejects_invalid_motion(LAYOUT, "bogus");
}

fn motion_pages(source: &str) -> [(String, bool); 3] {
    [
        "",
        r#" -exact-exit-animation="leave 1s""#,
        r#" -exact-layout-transition="1s ease""#,
    ]
    .map(|declaration| {
        let (_dir, mut request) = fixture(&source.replace("@motion", declaration));
        request.development = false;
        let mut page = crate::prepare(&request).unwrap();
        let html = String::from_utf8(page.files.remove("index.html").unwrap()).unwrap();
        (html, !declaration.is_empty())
    })
}

#[test]
fn ignored_motion_keeps_the_badge_relative_to_the_declaring_column() {
    let pages = motion_pages(
        r#"keyframes leave:
  to opacity=0
component App:
  view:
    column position="relative":
      box height=80
      column#card height=40@motion:
        text "Badge" position="absolute" top=0 left=0
"#,
    );
    for (page, positioned) in pages {
        let card = page
            .split('<')
            .find(|tag| tag.contains(r#"id="card""#))
            .unwrap();
        assert_eq!(card.contains("position:relative;"), positioned, "{page}");
        assert!(page.contains("position:absolute;"), "{page}");
    }
}

#[test]
fn ignored_motion_keeps_the_custom_button_reset() {
    let pages = motion_pages(
        r##"keyframes leave:
  to background-color="#333"
component App:
  view:
    button "Save"@motion
"##,
    );
    for (page, custom) in pages {
        let button = page
            .split('<')
            .find(|tag| tag.starts_with("button "))
            .unwrap();
        assert_eq!(button.contains("appearance:none;"), custom, "{page}");
        assert_eq!(button.contains("appearance:auto;"), !custom, "{page}");
        for reset in ["background:none;", "border:0;", "padding:0;"] {
            assert_eq!(button.contains(reset), custom, "{page}");
        }
    }
}
