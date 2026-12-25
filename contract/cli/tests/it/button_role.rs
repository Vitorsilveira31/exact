//! Header buttons that stand for the system's Close, Cancel and Done (LLP 1172.023.000 R10).

const EDITOR: &str = r#"routes nav:
  home "/":
    edit "/edit" modal
component App:
  state dirty = false
  action leave:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header:
            if dirty:
              button -exact-button-role="cancel" commandfor="discard" command="show-modal"
            else:
              button -exact-button-role="close" press=leave
            h1 "Editor"
            button press=leave -exact-button-role="confirm" -exact-return-presses="default"
          dialog id="discard" role="alertdialog" aria-label="Discard changes?":
            button "Keep editing" commandfor="discard" command="close"
            button "Discard" commandfor="discard" command="close" press=leave
"#;

#[test]
fn a_header_button_with_a_role_needs_no_title() {
    contract::compile(EDITOR).unwrap();
    for named in [
        r#"button "Save Deck" press=leave"#,
        r#"button aria-label="Save Deck" press=leave"#,
        r#"button press=leave"#,
    ] {
        contract::compile(&EDITOR.replace("button press=leave", named)).unwrap();
    }
    let title =
        "if dirty:\n              h1 \"Draft\"\n            else:\n              h1 \"Editor\"";
    contract::compile(&EDITOR.replace(r#"h1 "Editor""#, title)).unwrap();
    let shown = EDITOR.replace(
        r#"-exact-button-role="close" press=leave"#,
        "-exact-button-role=\"close\" press=leave:\n                image \"symbol:close\"",
    );
    contract::compile(&shown).unwrap();
}

#[test]
fn a_shared_close_button_keeps_its_role() {
    let cancel = r#"button -exact-button-role="cancel" commandfor="discard" command="show-modal""#;
    let close = r#"button -exact-button-role="close" press=leave"#;
    let twice = EDITOR.replace(cancel, "Leave(leave=leave)");
    let shared = twice.replace(close, "Leave(leave=leave)")
        + r#"component Leave(leave: action):
  view:
    button -exact-button-role="close" press=leave
"#;
    contract::compile(&shared).unwrap();
    let page = shared.replace("header:", "column:");
    let error = contract::compile(&page).unwrap_err().to_string();
    assert!(error.contains("`header`"), "{error}");
}

#[test]
fn a_role_is_refused_where_no_system_button_can_show_it() {
    let role = r#"-exact-button-role="close""#;
    for (bad, reason) in [
        (EDITOR.replace(role, ""), "lower-zero-size"),
        (
            EDITOR.replace(role, r#"-exact-button-role="done""#),
            r#""confirm""#,
        ),
        (
            EDITOR.replace(role, r#"-exact-button-role=(dirty ? "cancel" : "close")"#),
            "each arm of an `if`",
        ),
        (
            EDITOR.replace("else:\n              button", "else:\n              link"),
            "lower-",
        ),
        (
            EDITOR.replace("press=leave\n            h1", "\n            h1"),
            "`press`",
        ),
        (EDITOR.replace("header:", "column:"), "`header`"),
        (
            EDITOR.replace(r#"h1 "Editor""#, "h1 \"Editor\"\n            h2 \"Draft\""),
            "it has 2 headings",
        ),
        (
            EDITOR.replace(
                r#"h1 "Editor""#,
                "row:\n              h1 \"Editor\"\n              h2 \"Draft\"",
            ),
            "it has 2 headings",
        ),
        (
            EDITOR.replace(r#"h1 "Editor""#, "if dirty:\n              h1 \"Editor\""),
            "a condition decides",
        ),
        (
            EDITOR.replace(
                "          header:",
                "          if dirty:\n            column height=10\n          header:",
            ),
            "comes before it",
        ),
        (
            EDITOR.replace("header:", r#"header popover="auto":"#),
            "it can be hidden",
        ),
        (
            EDITOR.replace(r#"h1 "Editor""#, r#"text "Editor""#),
            "not all of it is a bar item",
        ),
        (
            EDITOR.replace(
                r#"h1 "Editor""#,
                r#"image "symbol:pencil" aria-label="Editor""#,
            ),
            "not all of it is a bar item",
        ),
        (
            EDITOR
                .replace(r#" -exact-return-presses="default""#, "")
                .replace("header:", r#"header appearance="none":"#),
            "draws itself with `appearance`",
        ),
        (
            EDITOR
                .replace(r#" -exact-return-presses="default""#, "")
                .replace(
                    "column navigationKey",
                    r#"column navigationBar="none" navigationKey"#,
                ),
            "`navigationBar=\"none\"`",
        ),
    ] {
        let error = contract::compile(&bad).unwrap_err().to_string();
        assert!(error.contains(reason), "{reason}: {error}");
    }
}

#[test]
fn only_apple_apps_have_system_toolbar_buttons() {
    let path = std::path::Path::new("app.contract");
    let source = EDITOR.replace(r#" -exact-return-presses="default""#, "");
    let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        if matches!(host, "ios" | "macos") {
            built.unwrap();
            saved.unwrap();
            continue;
        }
        let refusal = &built.unwrap_err()[0];
        assert_eq!(refusal.span.line, 14);
        assert!(refusal.message.contains(&format!("`{host}`")));
        assert!(refusal.message.contains("Remove `-exact-button-role`"));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn a_role_needs_the_bar_that_routes_bring() {
    let one = r#"component App:
  state shown = true
  action leave:
    shown = false
  view:
    main navigationKey="home":
      column navigationKey="home":
        header:
          button -exact-button-role="close" press=leave
          h1 "Editor"
"#;
    let error = contract::compile(one).unwrap_err().to_string();
    assert!(error.contains("`routes`"), "{error}");
    contract::compile(&one.replace(r#"-exact-button-role="close""#, r#""Close""#)).unwrap();
}
