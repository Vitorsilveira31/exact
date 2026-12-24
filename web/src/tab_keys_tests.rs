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
            Some(Keys::Roving),
        ),
        (
            "tablist",
            "if !gone:\n        button \"One\" role=\"tab\"",
            Some(Keys::Roving),
        ),
        (
            "toolbar",
            r#"button "One" tabindex=(gone ? -1 : 0)"#,
            Some(Keys::Roving),
        ),
        ("toolbar", r#"button "One""#, None),
        (
            "radiogroup",
            r#"button "One" role="radio""#,
            Some(Keys::Roving),
        ),
        (
            "menu",
            "button \"Open\"\n      button \"Save\"",
            Some(Keys::Roving),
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
            select(&Plan::new(&compiled)).script.and_then(|s| s.keys),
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
        (r#" popover="""#, Some(Keys::Menus)),
        (r#" popover="auto""#, Some(Keys::Menus)),
        (r#" popover="AUTO""#, Some(Keys::Menus)),
        (r#" popover=(kept ? "manual" : "auto")"#, Some(Keys::Menus)),
        (" popover=kind", Some(Keys::Menus)),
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
        assert_eq!(
            select(&Plan::new(&compiled)).script.and_then(|s| s.keys),
            expected,
            "{popover}"
        );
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
    let script = select_arms(&plan, selected).script;
    assert_eq!(script.and_then(|s| s.keys), Some(Keys::Tabs));
    assert_eq!(select_arms(&plan, BTreeMap::new()).script, None);
}

#[test]
fn only_an_automatic_menu_popover_selects_the_menu_exit() {
    for (child, expected) in [
        (r#"text "Docs""#, None),
        (
            "text:\n        text \"Docs\" href=\"/docs\"",
            Some((None, true)),
        ),
        (r#"input aria-label="Find""#, Some((None, true))),
        (
            "row role=\"toolbar\":\n        button \"Bold\"",
            Some((None, true)),
        ),
    ] {
        let text = format!(
            "component App:\n  view:\n    column role=\"menu\" id=\"menu\" popover=\"auto\":\n      {child}\n"
        );
        let script = select(&Plan::new(&contract::compile(&text).unwrap())).script;
        assert_eq!(script.map(|s| (s.keys, s.menu)), expected, "{child}");
    }
    for (menu, expected) in [
        (r#"popover="auto""#, Some((Some(Keys::Menus), true))),
        (r#"popover="manual""#, None),
        (r#"popover="hint""#, None),
        (r#"popover="auto" keydown=key"#, Some((None, true))),
        ("", None),
    ] {
        let compiled = contract::compile(&format!(
            r#"component App:
  state last = ""
  action key(value: string):
    last = value
  view:
    column role="menu" id="menu" {menu}:
      button "Save"
      text last
"#
        ))
        .unwrap();
        let script = select(&Plan::new(&compiled)).script;
        assert_eq!(script.map(|s| (s.keys, s.menu)), expected, "{menu}");
    }
}

#[test]
fn a_toolbar_keeps_the_arrows_of_a_shared_menu_button() {
    let source = r#"component App:
  state key = ""
  action remember(value: string):
    key = value
  view:
    column:
      row role="toolbar" keyup=remember:
        Tool(name="Sort")
        Tool(name="Order")
      column id="menu" role="menu" popover="auto":
        button "Name" role="menuitem"
      text key
component Tool:
  props:
    name: string
  view:
    button name popovertarget="menu"
"#;
    let compiled = contract::compile(source).unwrap();
    assert!(!compiled.component_uses.is_empty(), "the button is shared");
    let plan = Plan::new(&compiled);
    let selection = select(&plan);
    let marked = |id: &u32| {
        let role = props::direct(&plan, *id as usize, PropId::AccessibilityRole);
        role == Some("toolbar") && selection.marker(*id) == Some(("data-exact-keyup", ""))
    };
    assert!(selection.guarded_openers.iter().any(marked));
}

#[test]
fn a_menu_of_a_shared_component_selects_the_menu_entry_and_exit() {
    let source = r#"component App:
  view:
    column role="menu" id="menu" popover="auto":
      Item(name="Cut")
      Item(name="Copy")
component Item:
  props:
    name: string
  view:
    button name
"#;
    let compiled = contract::compile(source).unwrap();
    assert!(!compiled.component_uses.is_empty(), "the item is shared");
    let script = select(&Plan::new(&compiled)).script;
    let expected = Script {
        keys: Some(Keys::Menus),
        menu: true,
    };
    assert_eq!(script, Some(expected));
}

#[test]
fn a_menu_leaves_its_arrows_to_a_shared_item_that_hears_them() {
    // The arrows on an item that also opens a popover can still enter that popover.
    for (keys, value) in [
        ("keydown=hears", ""),
        ("keyup=hears", ""),
        (
            r#"keydown=hears popovertarget="menu" popovertargetaction="hide""#,
            "",
        ),
        (
            r#"keydown=hears commandfor="menu" command="hide-popover""#,
            "",
        ),
        (r#"keydown=hears popovertarget="details""#, "open"),
        (r#"keyup=hears popovertarget="details""#, ""),
    ] {
        let source = format!(
            r#"component App:
  state key = ""
  action remember(value: string):
    key = value
  view:
    column:
      column role="menu" id="menu" popover="auto":
        Item(name="Cut", hears=remember)
        Item(name="Copy", hears=remember)
      column id="details" popover="auto":
        text key
component Item:
  props:
    name: string
    hears: action(value: string)
  view:
    button name {keys}
"#
        );
        let compiled = contract::compile(&source).unwrap();
        assert!(!compiled.component_uses.is_empty(), "the item is shared");
        let plan = Plan::new(&compiled);
        let selection = select(&plan);
        let nodes = plan.nodes.iter().enumerate();
        let marks: Vec<_> = nodes
            .filter(|(_, node)| !node.handlers.is_empty())
            .map(|(id, _)| selection.marker(id as u32))
            .collect();
        assert_eq!(marks, [Some(("data-exact-key", value))], "{keys}");
        let script = install(selection.script.unwrap(), false);
        assert!(script.contains("members(p).some(n=>n.hasAttribute('data-exact-key'))"));
        assert!(script.contains(r#"n.closest('[data-exact-key=""],"#));
    }
}
