use super::*;

#[test]
fn status_announcement_selection_reads_roles_in_the_plan() {
    let selects = |role: &str| {
        let source = format!("component App\n  state on = false\n  state word = \"region\"\n  action flip\n    on = !on\n    word = \"status\"\n  view\n    button \"role=status\" press=flip role={role}\n");
        status_announcements(&contract::compile(&source).unwrap())
    };
    assert!(selects(r#""status""#) && selects(r#""alert""#) && selects("word"));
    assert!(selects(r#"(on ? "status" : "button")"#));
    assert!(!selects(r#"(on ? "switch" : "button")"#));
    assert!(!selects(r#""region""#));
}

#[test]
fn an_accessibility_role_or_state_selects_its_presenter_and_hello_and_notes_select_none() {
    assert!(!accessibility(&app_plan("hello")) && !accessibility(&app_plan("notes")));
    let tabs = app_plan("product-tabs");
    assert!(accessibility(&tabs));
    let (_, registry) = swift(&tabs.encode()).unwrap();
    assert!(
        registry.contains("exact_links_accessibility_walk(links)"),
        "{registry}"
    );
    let view = |body: &str| {
        let source = format!("component C\n  state on = false\n  view\n    column\n{body}");
        contract::compile(&source).unwrap()
    };
    assert!(!accessibility(&view(
        "      button aria-label=\"Go\"\n        text \"Go\"\n"
    )));
    assert!(!accessibility(&view(
        "      button aria-controls=\"x\" aria-label=\"Go\"\n        text \"Go\"\n"
    )));
    for body in [
        "      text \"Guide\" href=\"https://example.com/\"\n",
        "      text\n        text \"Guide\" href=\"/guide\"\n",
        "      row role=(on ? \"tablist\" : \"list\")\n",
        "      button aria-selected=on aria-label=\"Go\"\n        text \"Go\"\n",
        "      button role=\"switch\" aria-label=\"Enabled\"\n        text \"Enabled\"\n",
        "      progress aria-label=\"Busy\"\n",
    ] {
        let plan = view(body);
        assert!(accessibility(&plan), "{body}");
        assert!(!switch_control(&plan, false, false), "{body}");
    }
}
