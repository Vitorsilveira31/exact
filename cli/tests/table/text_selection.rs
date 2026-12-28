use super::{finding, run};

#[test]
fn linux_reports_and_clears_the_selection_of_a_selectable_paragraph() {
    let check = |body: &str| {
        let source = format!(
            "component App:\n  state selected = \"\"\n  action remember(e: Selection):\n    selected = e.text\n  action forget:\n    removeAllRanges()\n  action point(over: bool):\n    selected = over ? \"over\" : \"\"\n  view:\n    column:\n      button \"Clear\" press=forget\n      text selected\n      {body}\n"
        );
        let app = br#"{"app":{"id":"example.reader","name":"Reader"}}"#;
        let files: [(&str, &[u8]); 2] = [("app.json", app), ("app.contract", source.as_bytes())];
        run("exact check linux", &files).0
    };
    let out = check("text \"Words\" user-select=\"text\" selectionchange=remember");
    assert!(out.findings.is_empty(), "{:?}", out.findings);
    for body in [
        "text \"Words\" selectionchange=remember",
        "text \"Words\" user-select=\"text\" tabindex=0 selectionchange=remember",
        "text \"Words\" user-select=\"text\" hover=point selectionchange=remember",
        "button press=forget:\n        text \"Words\" user-select=\"text\" selectionchange=remember",
        "text:\n        text \"Words\" user-select=\"text\" selectionchange=remember",
        "input aria-label=\"Name\" selectionchange=forget",
    ] {
        let out = check(body);
        let found = finding(&out, "handlers.selectionchange-target");
        let found = found.unwrap_or_else(|| panic!("{body}: {:?}", out.findings));
        let hint = found.expected.as_deref().unwrap();
        assert!(hint.contains("On Android and Linux"), "{hint}");
    }
}
