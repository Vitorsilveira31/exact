use exact_static_web::{build, Build};
#[test]
#[ignore = "hourly: modal commands publish through the transaction boundary"]
fn modal_commands_publish_through_the_transaction_boundary() {
    let app =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../apps/web-fixture/dialog-command");
    let temp = tempfile::tempdir().unwrap();
    let result = build(&Build {
        app,
        out: temp.path().join("site"),
        development: false,
        fragment: None,
    });
    assert_eq!(result.exit_code, 0, "{:?}", result.findings);
    let html = std::fs::read_to_string(temp.path().join("site/index.html")).unwrap();
    if let Some(path) = std::env::var_os("EXACT_COMMANDS_PAGE") {
        std::fs::write(path, html).unwrap();
    }
}

#[test]
fn a_refused_modal_command_names_the_called_actions_file() {
    let temp = tempfile::tempdir().unwrap();
    // The publisher refuses sources outside the app's canonical directory.
    let root = temp.path().canonicalize().unwrap();
    let app = root.join("dialog-call");
    std::fs::create_dir(&app).unwrap();
    std::fs::write(
        app.join("app.json"),
        include_str!("../../apps/hello/app.json"),
    )
    .unwrap();
    std::fs::write(
        app.join("app.contract"),
        "use Pane from \"./pane.contract\"\ncomponent App\n  view\n    Pane()\n",
    )
    .unwrap();
    std::fs::write(
        app.join("pane.contract"),
        r#"component Pane
  members "./reveal.contract"
  state target = "confirm"
  action confirm
    reveal()
    showModal("confirm")
  view
    column
      button "Open" press=confirm
      dialog id="confirm" aria-label="Confirmation"
        text "Confirmation"
"#,
    )
    .unwrap();
    let callee = "members Pane\n  action reveal\n    showModal(target)\n";
    std::fs::write(app.join("reveal.contract"), callee).unwrap();

    let start = callee.find("showModal").unwrap();
    let range = exact_diag::Range::in_text(
        "dialog-call/reveal.contract",
        callee,
        start,
        start + "showModal".len(),
    );
    for development in [false, true] {
        let out = root.join(if development { "dev" } else { "release" });
        let result = build(&Build {
            app: app.clone(),
            out: out.clone(),
            development,
            fragment: None,
        });
        assert_eq!(result.exit_code, 1, "{:?}", result.findings);
        assert!(!out.exists());
        let [finding] = result.findings.as_slice() else {
            panic!("one refused call: {:?}", result.findings);
        };
        assert_eq!(finding.id, "web.static-required");
        assert!(finding.message.contains("needs a constant target id"));
        assert_eq!(
            finding.range.as_ref(),
            Some(&range),
            "the refusal must name the inlined call in its own file"
        );
    }
}

#[test]
fn only_a_reveal_that_names_another_action_ships_its_result() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().canonicalize().unwrap().join("reveal-then");
    std::fs::create_dir(&app).unwrap();
    std::fs::write(
        app.join("app.json"),
        include_str!("../../apps/hello/app.json"),
    )
    .unwrap();
    let source = r#"component App
  state last = ""
  action finished(outcome: string)
    last = outcome
  action show(outcome: string)
    scrollIntoView("end"THEN)
  view
    column
      button "Show" press=show("")
      text last id="end"
"#;
    for (then, exit_code, ships) in [
        ("", 0, false),
        (", then=finished", 0, true),
        (", then=show", 1, false),
    ] {
        std::fs::write(app.join("app.contract"), source.replace("THEN", then)).unwrap();
        let out = temp.path().join(format!("site{exit_code}{ships}"));
        let result = build(&Build {
            app: app.clone(),
            out: out.clone(),
            development: false,
            fragment: None,
        });
        assert_eq!(result.exit_code, exit_code, "{:?}", result.findings);
        let refused = |f: &&exact_diag::Diagnostic| f.message.contains("from a `task`");
        assert_eq!(
            result.findings.iter().filter(refused).count(),
            exit_code as usize
        );
        let page = std::fs::read_to_string(out.join("index.html")).unwrap_or_default();
        assert_eq!(page.contains("beginReveal"), ships, "{then}");
    }
}

#[test]
fn an_action_that_names_itself_for_a_selection_is_refused() {
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().canonicalize().unwrap().join("selection-then");
    std::fs::create_dir(&app).unwrap();
    std::fs::write(
        app.join("app.json"),
        include_str!("../../apps/hello/app.json"),
    )
    .unwrap();
    for (retry, exit_code) in [("", 0), (", then=again", 1)] {
        let source = format!(
            r#"component App
  state last = ""
  action again(outcome: string, start: number, end: number)
    last = outcome
    setSelectionRange("draft", 0, 1{retry})
  action pick
    setSelectionRange("draft", 1, 2, then=again)
  view
    column
      input id="draft" aria-label="Draft" value="abc"
      button "Pick" press=pick
      text last
"#
        );
        std::fs::write(app.join("app.contract"), source).unwrap();
        let result = build(&Build {
            app: app.clone(),
            out: temp.path().join(format!("site-{exit_code}")),
            development: false,
            fragment: None,
        });
        assert_eq!(result.exit_code, exit_code, "{:?}", result.findings);
        let refused = |f: &exact_diag::Diagnostic| f.message.contains("the same call again");
        assert_eq!(result.findings.iter().any(refused), exit_code != 0);
    }
}
