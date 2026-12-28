//! An alert that asks for the platform's caution symbol (LLP 1258.001).

const QUIT: &str = r#"component App:
  state open = true
  action leave:
    open = false
  view:
    column:
      button "Quit" commandfor="lost" command="show-modal"
      dialog id="lost" role="alertdialog" -exact-severity="critical" aria-label="Quit without saving?":
        text "The last save failed."
        button "Quit" press=leave destructive=true commandfor="lost" command="close"
        button "Cancel" commandfor="lost" command="close"
"#;

#[test]
fn only_apple_apps_can_ask_for_a_critical_alert() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, QUIT).unwrap();
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        if matches!(host, "ios" | "macos") {
            built.unwrap();
            saved.unwrap();
            continue;
        }
        let refusal = &built.unwrap_err()[0];
        assert_eq!(refusal.span.line, 8);
        assert!(refusal.message.contains(&format!("`{host}`")));
        assert!(refusal.message.contains("Remove `-exact-severity`"));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn a_severity_is_one_literal_word_on_an_alert() {
    let written = r#"-exact-severity="critical""#;
    for (from, to, reason) in [
        (written, r#"-exact-severity="warning""#, "two dialogs"),
        (written, "-exact-severity=true", "two dialogs"),
        (
            written,
            r#"-exact-severity=(open ? "critical" : "")"#,
            "two dialogs",
        ),
        (written, r#"severity="critical""#, "-exact-severity"),
        (r#"role="alertdialog""#, "", r#"`role="alertdialog"`"#),
        (
            "text \"The last save failed.\"",
            r#"text "The last save failed." -exact-severity="critical""#,
            r#"`role="alertdialog"`"#,
        ),
    ] {
        let error = contract::compile(&QUIT.replace(from, to))
            .unwrap_err()
            .to_string();
        assert!(error.contains(reason), "{to}: {error}");
    }
}
