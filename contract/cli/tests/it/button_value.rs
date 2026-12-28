//! The value that a screen reader reads after the name of a button (LLP 1172.015 E3).

const READING: &str = r#"component App:
  state reading = "せい"
  state later: string? = none
  action edit:
    reading = "なま"
  view:
    column:
      button reading press=edit aria-label="Edit reading for 生" -exact-accessibility-value=reading
"#;

#[test]
fn a_host_reads_the_value_of_a_button_or_refuses_it() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, READING).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, READING);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(host, "ios" | "macos" | "android") {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 8);
        assert!(refusal.message.contains("put the value into `aria-label`"));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn only_a_button_has_this_value() {
    let app = |line: &str| {
        let start = READING.find("button ").unwrap();
        contract::compile(&format!("{}{line}\n", &READING[..start]))
    };
    let value = "press=edit -exact-accessibility-value=reading";
    app(&format!("button reading {value}")).unwrap();
    app(&format!("button reading role=\"button\" {value}")).unwrap();
    app(&format!("row role=\"button\" aria-label=\"Edit\" {value}")).unwrap();
    for (line, remedy) in [
        (format!("row aria-label=\"Edit\" {value}"), "with `role=\"button\"`"),
        (format!("button reading role=\"radio\" {value}"), "with `role=\"button\"`"),
        (
            "row role=\"slider\" aria-label=\"Size\" aria-valuenow=1 -exact-accessibility-value=reading".into(),
            "takes `aria-valuetext`",
        ),
        (
            "button reading press=edit accessibilityValue=reading".into(),
            "`-exact-accessibility-value`",
        ),
        (
            "button reading press=edit aria-valuetext=reading".into(),
            "Write `-exact-accessibility-value`",
        ),
        (
            "row role=\"button\" aria-label=\"Edit\" press=edit aria-valuetext=reading".into(),
            "Write `-exact-accessibility-value`",
        ),
        (
            "button reading press=edit -exact-accessibility-value=3".into(),
            "string",
        ),
        (
            "button reading press=edit -exact-accessibility-value=later".into(),
            "string",
        ),
    ] {
        let error = app(&line).unwrap_err().to_string();
        assert!(error.contains(remedy), "{line}: {error}");
    }
}

#[test]
fn warn_when_the_navigation_bar_drops_a_button_value_or_input_labels() {
    let app = |bar: &str, page: &str| {
        format!(
            r#"routes nav:
  home "/"
component App:
  state reading = "せい"
  action edit:
    reading = "なま"
  view:
    main navigationKey=`${{top(nav).id}}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}` position="absolute" inset=0:
          header:
            {bar}
          {page}
"#
        )
    };
    let title = r#"text "Reader" role="heading""#;
    let unread = |line| [("lower-header-unplaced".to_owned(), line)];
    for option in [
        "-exact-accessibility-value=reading",
        "-exact-input-labels=[\"Edit\"]",
    ] {
        let button = format!("button \"Edit\" press=edit {option}");
        let bar = format!("{title}\n            {button}");
        assert_eq!(crate::warnings::warned(&app(&bar, "")), unread(13));
        assert_eq!(crate::warnings::warned(&app(title, &button)), []);
    }
    let tapped_title = format!(
        "row press=edit role=\"button\" aria-label=\"Edit reading\" -exact-accessibility-value=reading:\n              {title}"
    );
    assert_eq!(crate::warnings::warned(&app(&tapped_title, "")), unread(12));
}
