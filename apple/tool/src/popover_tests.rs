use super::*;

#[test]
fn popover_range_needs_a_plain_editor() {
    let source = r#"component App:
  action invoke:
    showPopover("reading", source="sentence", selectionStart=2, selectionEnd=4)
  view:
    column:
      textarea id="sentence" aria-label="Sentence" value="😀漢字"
      button "Invoke" press=invoke
      column id="reading" popover="auto":
        text "Reading"
"#;
    let (dir, plan) = compile_ios_plan(source);
    admit_ios_plan(&plan, dir.path(), false).unwrap();
    for bad in [r#"input type="password""#, r#"textarea markup="markdown""#] {
        let (dir, plan) = compile_ios_plan(&source.replace("textarea", bad));
        let errors = admit_ios_plan(&plan, dir.path(), false).unwrap_err();
        assert!(
            errors.iter().any(|r| r
                .guidance
                .as_deref()
                .is_some_and(|s| s.contains("selectionStart"))),
            "{errors:?}"
        );
    }
}

#[test]
fn a_button_opener_cannot_mask_an_invalid_popover_command() {
    for command in [
        r#"showPopover("details", source="absent")"#,
        r#"showPopover("details", source=(on ? "absent" : "anchor"))"#,
        r#"showPopover(on ? "missing" : "details")"#,
        r#"hidePopover("missing")"#,
    ] {
        let source = format!(
            r#"component App:
  state on = true
  action invoke:
    {command}
  view:
    main:
      button "Open" popovertarget="details"
      button "Invoke" id="anchor" press=invoke
      column id="details" popover="manual":
        text "Details"
"#
        );
        let (dir, plan) = compile_ios_plan(&source);
        let errors = admit_ios_plan(&plan, dir.path(), false).expect_err(command);
        assert!(
            errors
                .iter()
                .any(|r| r.key.as_deref() == Some("host.ios.unpresented-popover")),
            "{command}: {errors:?}"
        );
    }
}
