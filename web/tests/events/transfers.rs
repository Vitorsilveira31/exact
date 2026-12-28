//! Dragged, dropped, pasted and copied data.
use super::*;

#[test]
fn event_payloads_only_require_a_picker_for_a_drop_that_takes_files() {
    let source = r#"component App:
  state count = 0
  action receive(e: DragEvent):
    count = count + e.files.length
  view:
    column drop=receive:
      text count.toString()
"#;
    let (temp, result) = build_source(source);
    assert_ne!(result.exit_code, 0);
    assert!(
        result
            .findings
            .iter()
            .any(|d| d.message.contains("pickFiles")),
        "{:?}",
        result.findings
    );
    let app = temp.path().join("app");
    std::fs::write(
        app.join("app.contract"),
        source
            .replace("(e: DragEvent)", "")
            .replace("e.files.length", "1"),
    )
    .unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.example.drop","name":"Drop"},"modules":["app-sources"]}"#,
    )
    .unwrap();
    std::fs::write(app.join("app.ts"), "export const unused = 1").unwrap();
    let out = temp.path().join("plain");
    let result = exact_static_web::build_unmeasured(&exact_static_web::Build {
        app,
        out: out.clone(),
        development: false,
        fragment: None,
    });
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    let html = std::fs::read_to_string(out.join("index.html")).unwrap();
    assert!(html.contains("dragover"));
    assert!(!html.contains("exact-modules."));
}

#[test]
fn event_payloads_of_a_drag_need_a_drop_action() {
    let entry = root().join("apps/web-fixture/events/app.contract");
    let source = |events: &str| {
        format!(
            r#"component App:
  state over = false
  action enter:
    over = true
  action leave:
    over = false
  view:
    column {events}:
      text `${{over}}`
"#
        )
    };
    let drag = "dragenter=enter dragleave=leave";
    let findings = exact_static_web::check_source(&entry, &source(&format!("{drag} drop=leave")));
    assert!(findings.is_empty(), "{findings:?}");
    let findings = exact_static_web::check_source(&entry, &source(drag));
    for event in ["dragenter", "dragleave"] {
        let reason = format!("{event} needs a `drop` action");
        assert!(
            findings
                .iter()
                .any(|d| d.message.contains(&reason) && d.range.is_some()),
            "{findings:?}"
        );
    }
    // Files over one element never reach a drop target beside it.
    let zones = |around: &str, inside: &str, beside: &str| {
        format!(
            r#"component App:
  state over = false
  action enter:
    over = true
  action got:
    over = false
  view:
    column:
      column{around}:
        Zone():
          text `${{over}}` dragenter=enter
      column{beside}:
        text "Other"
component Zone:
  slot
  state taken = false
  action got:
    taken = true
  view:
    column{inside}:
      children
"#
        )
    };
    for (around, inside, beside, heard) in [
        (" drop=got", "", "", true),
        ("", " drop=got", "", true),
        ("", "", " drop=got", false),
    ] {
        let findings = exact_static_web::check_source(&entry, &zones(around, inside, beside));
        assert_eq!(findings.is_empty(), heard, "{findings:?}");
    }
    // A page that only takes files carries none of the tracking.
    let html = published_html(&source("drop=leave"));
    assert!(html.contains("dragover") && !html.contains("dragenter"));
}

#[test]
fn event_payloads_of_a_drop_follow_the_types_its_target_names() {
    let entry = root().join("apps/web-fixture/events/app.contract");
    let source = |zone: &str, reads: &str| {
        format!(
            r#"component App:
  state seen = 0
  action receive(e: DragEvent):
    seen = {reads}.length
  view:
    column{zone}:
      text seen.toString()
"#
        )
    };
    let refused = |zone: &str| {
        let findings = exact_static_web::check_source(&entry, &source(zone, "e.items"));
        findings
            .iter()
            .map(|d| d.message.as_str())
            .collect::<Vec<_>>()
            .join("\n")
    };
    // Text needs no module that picks files.
    assert_eq!(refused(r#" dropAccept="text/plain" drop=receive"#), "");
    for (zone, reason) in [
        (
            r#" dropAccept="text/plain, .csv" drop=receive"#,
            "pickFiles",
        ),
        (
            r#" dropAccept="text/plain, x-exact/card" drop=receive"#,
            "can carry `x-exact/card`",
        ),
        (
            r#" dropAccept="X-Exact/card" drop=receive"#,
            "can carry `X-Exact/card`",
        ),
        (r#" dropAccept="csv" drop=receive"#, "cannot name `csv`"),
        (r#" dropAccept="image/*," drop=receive"#, "cannot name ``"),
    ] {
        let message = refused(zone);
        assert!(message.contains(reason), "{zone}: {message}");
    }
    // A page without a drop target has none of this, and only a target for files guards the page.
    let guard = "e.composedPath()[0].closest";
    let page = |zone: &str| {
        published_html(
            &source(zone, "e.items")
                .replace("(e: DragEvent)", "")
                .replace("e.items", "\"a\""),
        )
    };
    for (zone, guards, lists) in [
        (" pointerdown=receive", false, false),
        (" drop=receive", true, false),
        (r#" dropAccept=".csv" drop=receive"#, true, true),
        (r#" dropAccept="text/plain" drop=receive"#, false, true),
    ] {
        let html = page(zone);
        assert_eq!(html.contains(guard), guards, "{zone}");
        assert_eq!(html.contains("dropAccepts"), lists, "{zone}");
        assert_eq!(html.contains("dragover"), zone.contains("drop="), "{zone}");
    }
}

#[test]
fn event_payloads_of_a_paste_need_a_picker_only_for_files() {
    let entry = root().join("apps/web-fixture/events/app.contract");
    let source = |field: &str, event: &str| {
        format!(
            r#"component App:
  state seen = ""
  action pasted(e: ClipboardEvent):
    seen = {event}
  view:
    column:
      {field} paste=pasted aria-label="Note"
      text seen
"#
        )
    };
    let findings = |field, event| exact_static_web::check_source(&entry, &source(field, event));
    for field in [
        "textarea",
        "input",
        "input type=\"email\"",
        "column role=\"grid\" tabindex=0",
    ] {
        let findings = findings(field, "e.text");
        assert!(findings.is_empty(), "{field}: {findings:?}");
    }
    for field in ["input type=\"password\"", "input type=\"search\"", "column"] {
        let findings = findings(field, "e.text");
        assert!(
            findings
                .iter()
                .any(|d| d.message.contains("paste needs a `textarea`") && d.range.is_some()),
            "{field}: {findings:?}"
        );
        // The refused handler is the whole report: no count of handlers follows.
        assert!(
            findings.iter().all(|d| !d.message.contains("census")),
            "{field}: {findings:?}"
        );
    }
    let html = published_html(&source("textarea", "e.text"));
    assert!(html.contains("attachPaste("));
    // The document listens for a paste only when an element that is no field takes one.
    let copies = source("textarea", "e.text").replace(
        "      text seen",
        "      input value=\"own\" copy=copied aria-label=\"Own\"\n      text seen",
    );
    let copies = copies.replace(
        "  view:",
        "  action copied:\n    seen = \"copied\"\n  view:",
    );
    let html = published_html(&copies);
    assert!(html.contains("addEventListener('beforecopy'"));
    assert!(!html.contains("beforepaste") && !html.contains("readPaste"));
    assert!(!html.contains("beforecut"));
    let html = published_html(&source("column tabindex=0", "e.text"));
    assert!(html.contains("addEventListener('beforepaste'") && !html.contains("beforecopy"));
    assert!(!html.contains("html.length"));
    assert!(!html.contains("filePaste("));
    let (_temp, result) = build_source(&source("textarea", "e.files.map(f => f.path).join(\",\")"));
    assert!(
        result
            .findings
            .iter()
            .any(|d| d.message.contains("a paste action reading `files`")
                && d.message.contains("pickFiles")),
        "{:?}",
        result.findings
    );
}

#[test]
fn a_copy_and_a_cut_need_an_element_that_takes_the_focus() {
    let entry = root().join("apps/web-fixture/events/app.contract");
    let findings = exact_static_web::check_source(&entry, &copy_source(" tabindex=0"));
    assert!(findings.is_empty(), "{findings:?}");
    let findings = exact_static_web::check_source(&entry, &copy_source(""));
    let refused = |d: &exact_diag::Diagnostic, event| {
        d.message.starts_with(event) && d.message.contains("Add `tabindex=0`") && d.range.is_some()
    };
    assert!(
        matches!(&findings[..], [copy, cut] if refused(copy, "copy") && refused(cut, "cut")),
        "{findings:?}"
    );
    // A field already tells its own cut.
    let field = copy_source("").replace(
        "column copy=copied cut=copied:\n      text copies.toString()",
        "input value=copies.toString() copy=copied cut=copied aria-label=\"Copies\"",
    );
    let findings = exact_static_web::check_source(&entry, &field);
    assert!(
        matches!(&findings[..], [d] if d.message.contains("A field keeps the browser's cut")),
        "{findings:?}"
    );
}
