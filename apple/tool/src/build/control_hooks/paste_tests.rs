use super::super::*;

fn plan(field: &str) -> exact_plan::Plan {
    // The record has its HTML in a plan with one reader of it.
    let html = if field.contains("=read") {
        "e.html"
    } else {
        "some(e.text)"
    };
    contract::compile(&format!(
        r#"component App:
  state hidden = true
  state log = ""
  state page: string? = none
  action pasted(e: ClipboardEvent):
    log = e.text
  action read(e: ClipboardEvent):
    page = {html}
  action selected(e: InputEvent):
    hidden = e.selectionStart == 0
  action saved:
    hidden = false
  view:
    column:
      {field}
"#
    ))
    .unwrap()
}

#[test]
fn ios_admits_a_paste_only_on_an_editor_that_reports_it() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(
        dir.path().join("app.json"),
        r#"{"app":{"id":"org.example.paste","name":"Paste"}}"#,
    )
    .unwrap();
    let alert = r#"button "Rename" command="show-modal" commandfor="rename"
      dialog id="rename" role="alertdialog":
        text "Rename"
        input aria-label="Name" paste=pasted
        button "Cancel" command="close" commandfor="rename"
        button "Done" press=saved command="close" commandfor="rename""#;
    for (field, admitted) in [
        (r#"textarea aria-label="Note" paste=pasted"#, true),
        (r#"textarea aria-label="Note" paste=read"#, true),
        (r#"input aria-label="Title" paste=pasted"#, true),
        (
            r#"input type="password" aria-label="Key" paste=pasted"#,
            false,
        ),
        (
            r#"input type=(hidden ? "search" : "text") aria-label="Find" paste=pasted"#,
            false,
        ),
        (
            r#"input type="email" multiple=true aria-label="To" paste=pasted"#,
            false,
        ),
        (r#"button "Save" paste=pasted"#, false),
        (alert, false),
        (&alert.replace(" paste=pasted", ""), true),
    ] {
        let plan = plan(field);
        for is_origin in [false, true] {
            let refusals = crate::admit::check_ios_plan(&plan, dir.path(), is_origin, true)
                .err()
                .unwrap_or_default();
            let pastes: Vec<_> = refusals
                .iter()
                .filter(|r| r.key.as_deref() == Some("handlers.event.paste"))
                .collect();
            if admitted && !is_origin {
                assert!(refusals.is_empty(), "{field}: {refusals:?}");
            } else if !field.contains("paste=") {
                assert!(pastes.is_empty(), "{field}: {refusals:?}");
            } else {
                assert_eq!(pastes.len(), 1, "{field}: {refusals:?}");
                assert_eq!(pastes[0].message.contains("Origin"), is_origin);
                assert_eq!(pastes[0].nodes.len(), 1);
                assert!(pastes[0].guidance.is_some());
            }
        }
    }
}

#[test]
fn only_a_paste_handler_links_the_paste_report() {
    let area = r#"textarea aria-label="Note""#;
    let line = r#"input aria-label="Title" padding=8"#;
    for (field, handler, base) in [
        (area, "", None),
        (area, "selectionchange=selected", None),
        (
            area,
            "paste=pasted",
            Some("typealias PasteAreaBase = SceneTextArea"),
        ),
        (
            area,
            "paste=read",
            Some("typealias PasteAreaBase = SceneTextArea"),
        ),
        (line, "", None),
        (
            line,
            "paste=pasted",
            Some("typealias PasteFieldBase = InsetTextField"),
        ),
    ] {
        let plan = plan(&format!("{field} {handler}"));
        let mut hooks = SwiftHooks {
            field: true,
            textarea: crate::selection::textarea(&plan),
            padded_fields: crate::selection::field_insets(&plan),
            ..Default::default()
        };
        let mut sources = Vec::new();
        hooks.select_paste(&plan, false, &mut sources);
        let mut links = String::new();
        hooks.emit(&mut links);
        let linked = |name: &str| sources.iter().any(|path| path.ends_with(name));
        assert_eq!(
            linked("PasteReport.swift"),
            base.is_some(),
            "{field} {handler}"
        );
        assert_eq!(sources.is_empty(), base.is_none());
        assert_eq!(linked("AreaPaste.swift"), base.is_some() && field == area);
        assert_eq!(linked("PasteHTML.swift"), handler == "paste=read");
        assert_eq!(
            links.contains("Paste"),
            base.is_some(),
            "{field} {handler}: {links}"
        );
        assert!(base.is_none_or(|base| links.contains(base)), "{links}");
    }
}
