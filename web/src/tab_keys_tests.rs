use super::*;

#[test]
fn select_detects_unauthored_and_authored_tablists() {
    let compiled = contract::compile(
        r#"component App:
  state key = ""
  action remember(value: string):
    key = value
  view:
    column:
      row role="tablist":
        button role="tab" keyup=remember:
          text key
      row role="tablist":
        button role="tab":
          text "Two"
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    let selection = select(&plan);
    assert!(selection.script.is_some());
    assert_eq!(selection.authored, BTreeSet::from([1]));
}

#[test]
fn recovery_is_selected_by_the_group_that_can_lose_its_stop() {
    let cases = [
        (
            "tablist",
            r#"button "One" role="tab" disabled=gone"#,
            Some(Script::Roving),
        ),
        (
            "tablist",
            "if !gone:\n        button \"One\" role=\"tab\"",
            Some(Script::Roving),
        ),
        (
            "toolbar",
            r#"button "One" tabindex=(gone ? -1 : 0)"#,
            Some(Script::Roving),
        ),
        ("toolbar", r#"button "One""#, None),
        (
            "radiogroup",
            r#"button "One" role="radio""#,
            Some(Script::Roving),
        ),
        (
            "menu",
            "button \"Open\"\n      button \"Save\"",
            Some(Script::Roving),
        ),
        ("group", r#"button "One" disabled=gone tabindex=0"#, None),
    ];
    for (role, children, expected) in cases {
        let compiled = contract::compile(&format!(
            r#"component App:
  state gone = false
  action hide:
    gone = true
  view:
    row role="{role}":
      {children}
      button "Hide" press=hide
"#
        ))
        .unwrap();
        assert_eq!(
            select(&Plan::new(&compiled)).script,
            expected,
            "{role} {children}"
        );
    }
}

#[test]
fn a_menu_with_one_item_selects_recovery_where_it_can_take_focus() {
    for (popover, expected) in [
        ("", None),
        (r#" popover="manual""#, None),
        (r#" popover="hint""#, None),
        (r#" popover=(kept ? "manual" : "hint")"#, None),
        (r#" popover="""#, Some(Script::Menus)),
        (r#" popover="auto""#, Some(Script::Menus)),
        (r#" popover="AUTO""#, Some(Script::Menus)),
        (
            r#" popover=(kept ? "manual" : "auto")"#,
            Some(Script::Menus),
        ),
        (" popover=kind", Some(Script::Menus)),
    ] {
        let compiled = contract::compile(&format!(
            r#"component App:
  state kept = false
  state kind = "auto"
  action keep:
    kept = true
    kind = "manual"
  view:
    column:
      button "Sort" press=keep popovertarget="sort"
      column id="sort" role="menu"{popover}:
        button "Name" role="menuitem" press=keep
"#
        ))
        .unwrap();
        assert_eq!(select(&Plan::new(&compiled)).script, expected, "{popover}");
    }
}

#[test]
fn a_menu_button_keeps_the_arrows_that_a_keyup_action_hears_on_it() {
    let row = r#" role="toolbar""#;
    let (target, command) = (
        r#"popovertarget="sort""#,
        r#"commandfor="sort" command="toggle-popover""#,
    );
    for (toolbar, menu, button, kept) in [
        (format!("{row} keydown=remember"), target, "", false),
        (format!("{row} keyup=remember"), target, "", true),
        (" keyup=remember".into(), target, "", false),
        (row.into(), target, " keydown=remember", false),
        (row.into(), target, " keyup=remember", true),
        (String::new(), target, " keyup=remember", true),
        (String::new(), command, " keyup=remember", true),
    ] {
        let compiled = contract::compile(&format!(
            r#"component App:
  state key = ""
  action remember(value: string):
    key = value
  view:
    column:
      row{toolbar}:
        button "Sort" {menu}{button}
        button "Hide" popovertarget="sort" popovertargetaction="hide" keyup=remember
        button "Info" popovertarget="info" keyup=remember
        button "Filter" commandfor="filter" command="show-modal" keyup=remember
      column id="info" popover="auto":
        text "Details"
      dialog id="filter" aria-label="Filter":
        text "Filter"
      column id="sort" role="menu" popover="auto":
        button "Name" role="menuitem"
      text key
"#
        ))
        .unwrap();
        let plan = Plan::new(&compiled);
        let selection = select(&plan);
        assert!(selection.authored.is_empty());
        let opener = selection.guarded_openers.iter().map(|id| {
            let names = |prop| props::direct(&plan, *id as usize, prop);
            names(PropId::Popovertarget).or(names(PropId::Commandfor))
        });
        assert!(
            opener.eq(kept.then_some(Some("sort"))),
            "{toolbar} {menu}{button}"
        );
    }
}

#[test]
fn a_selected_arm_takes_precedence_without_changing_the_cached_guard() {
    let compiled = contract::compile(
        r#"component App:
  view:
    column:
      if false:
        row role="tablist":
          button "One" role="tab"
          button "Two" role="tab"
"#,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    assert_eq!(select_arms(&plan, BTreeMap::new()).script, None);
    let selected = BTreeMap::from([(0, 0)]);
    assert_eq!(select_arms(&plan, selected).script, Some(Script::Tabs));
    assert_eq!(select_arms(&plan, BTreeMap::new()).script, None);
}
