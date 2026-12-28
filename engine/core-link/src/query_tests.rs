use super::material_sp;

#[test]
fn only_named_text_selects_material_samples() {
    let samples = |node| {
        let source = format!("component App:\n  state flag = true\n  view:\n    {node}\n");
        material_sp(&contract::compile(&source).unwrap())
    };
    for node in [
        r#"text "a""#,
        r#"text "a" font-size=16"#,
        r#"text "a" font-size="1rem""#,
    ] {
        assert_eq!(samples(node), "0", "{node}");
    }
    for node in [
        r#"h1 "a""#,
        r#"text "a" font="-exact-title1""#,
        r#"text "a" font-size="min(-exact-title1, 32px)""#,
        r#"text "a" font-size=(flag ? "-exact-caption2" : "12px")"#,
    ] {
        assert_eq!(samples(node), "11,12,14,16,20,22,24,28,32,36,44", "{node}");
    }
}

#[test]
fn rounded_clips_require_both_a_clip_and_corners_on_its_owner() {
    let selects = |node: &str| {
        let source =
            format!("component App:\n  state r = 12\n  view:\n    {node}:\n      text \"Row\"\n");
        crate::plan_uses_android_rounded_clips(&contract::compile(&source).unwrap())
    };
    assert!(!selects("box"));
    assert!(!selects("box border-radius=12"));
    assert!(!selects(r#"box border-radius=12 overflow="visible""#));
    assert!(!selects("scroll height=80"));
    for radius in ["0", r#""0px""#, r#""0%""#, r#""0.0em""#, r#""0rem""#] {
        let node = format!("scroll height=80 border-radius={radius}");
        assert!(!selects(&node), "{node}");
    }
    assert!(selects(r#"scroll height=80 border-radius="0.5%""#));
    assert!(!selects(r#"box overflow="hidden""#));
    assert!(selects(r#"box border-radius=12 overflow="hidden""#));
    assert!(selects("scroll height=80 border-top-left-radius=r"));
}

#[test]
fn android_opens_the_menu_of_a_held_button_and_links_that_only_where_asked() {
    let answers = |button: &str| {
        let source = format!(
            "component App:\n  state n = 0\n  action back:\n    n = n + 1\n  view:\n    column:\n      button \"Back\" {button}\n      column id=\"history\" popover=\"auto\" role=\"menu\":\n        button \"First\" press=back\n"
        );
        let plan = contract::compile(&source).unwrap();
        let mut refusals = crate::android_presenter_refusals(&plan);
        assert!(refusals.next().is_none(), "{button}");
        crate::plan_uses_context_menus(&plan)
    };
    assert!(answers(r#"press=back contextPopover="history""#));
    assert!(answers("contextmenu=back"));
    assert!(!answers(r#"press=back popovertarget="history""#));
}

#[test]
fn any_hit_slop_edge_selects_the_android_reader() {
    let selects = |style: &str| {
        let source = format!("component App:\n  view:\n    button \"Add\" {style}\n");
        let plan = contract::compile(&source).unwrap();
        assert!(
            crate::android_presenter_refusals(&plan).next().is_none(),
            "{style}"
        );
        crate::plan_uses_hit_slop(&plan)
    };
    assert!(!selects("padding=8"));
    assert!(selects(r#"-exact-hit-slop="8px""#));
    assert!(selects(r#"-exact-hit-slop="0 0 0 4px""#));
}

#[test]
fn each_plan_flag_has_one_searchable_name() {
    for pair in super::FLAGS.windows(2) {
        assert!(pair[0].0 < pair[1].0, "{} before {}", pair[0].0, pair[1].0);
    }
}

#[test]
fn android_refuses_a_field_command_without_its_presenter() {
    for command in ["blur()", r#"format("note", "bold")"#] {
        let source = format!(
            r#"component App:
  state note = ""
  action go:
    {command}
  view:
    column:
      button "Go" press=go
      textarea id="note" bind=note markup="markdown" aria-label="Note"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let check = |fields| crate::check_android_commands(&plan, fields, false, false);
        assert_eq!(check(true), Ok(()), "{command}");
        let error = check(false).expect_err(command);
        assert!(error.contains("exact_field_commands"), "{command}: {error}");
    }
}

#[test]
fn android_draws_markdown_fields_without_pills() {
    for (markup, field, refused) in [
        ("", false, false),
        (r#"markup="none""#, false, false),
        (r#"markup="markdown""#, true, false),
        (r#"markup=(styled ? "markdown" : "none")"#, true, false),
        (r#"atoms="who" atomFaces=[]"#, false, false),
        (r#"markup="markdown" atoms="who" atomFaces=[]"#, true, true),
    ] {
        let source = format!(
            r#"atom who link="who:"
component App:
  state styled = true
  state page = "- [ ] Send the notes"
  view:
    column:
      text page markup="markdown"
      textarea bind=page aria-label="Page" {markup}
"#
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(crate::plan_uses_markdown_field(&plan), field, "{markup}");
        let gaps: Vec<_> = crate::android_presenter_refusals(&plan).collect();
        assert_eq!(gaps.len(), usize::from(refused), "{markup}");
        if let Some(gap) = gaps.first() {
            assert_eq!(gap.key, "prop.markup");
            assert_eq!(gap.sites.len(), 1);
            assert!(gap.message.contains("textarea") && gap.repair.contains("Remove"));
        }
        assert_eq!(crate::emit_android(&plan).is_err(), refused, "{markup}");
    }
}
