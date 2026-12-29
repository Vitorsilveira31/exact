use super::select_opt_in_hosts;
use crate::build::{core_archive_recipe, core_product::Selected, BuildAction};

fn page(tabs: &str) -> String {
    format!(
        r#"
routes nav:
  tab home "/"
  tab more "/more"
component App:
  action pick(tab: string):
    nav = select(nav, tab)
  view:
    column width="100%" height="100%" navigationKey=`${{top(nav).id}}`:
      text "Home"
      row role="tablist"{tabs}:
        for tab in ["home", "more"] key=tab:
          button role="tab" aria-selected=(nav.tab == tab) press=pick(tab) flex=1:
            image "symbol:book"
            text tab
"#
    )
}

fn check(source: &str, dynamic_core: bool, sidebar_content: Option<bool>) -> (bool, bool, bool) {
    let mut sources = Vec::new();
    let plan = contract::compile(source).unwrap();
    let mut own = Selected::of(&BuildAction::Link);
    let hooks = select_opt_in_hosts(
        &plan,
        &crate::root().join("apps/hello"),
        false,
        false,
        dynamic_core,
        &mut sources,
        &own,
    )
    .unwrap();
    own.config.select_controls(&hooks);
    let core = own.ios_plan(false, ("rust-native", "aarch64-apple-ios", "session"), true);
    let args = core_archive_recipe("out", &core, Some("links.rs")).unwrap();
    let linked = |name: &str| sources.iter().any(|s| s.ends_with(name));
    assert_eq!(
        linked("tabs/TabBarLayout.swift"),
        linked("tabs/TabBarHost.swift")
    );
    let enabled = |flag: &str| args.iter().any(|arg| arg.contains(flag));
    let sections = dynamic_core || sidebar_content.is_some();
    let compact = dynamic_core || source.contains("compact-in(");
    let separate = dynamic_core || source.contains("tabPlacement");
    assert_eq!(
        linked("tabs/TabPresentation.swift"),
        dynamic_core || source.contains("tabBarPlacement")
    );
    assert_eq!(linked("tabs/SidebarSections.swift"), sections);
    let supplements = dynamic_core || sidebar_content == Some(true);
    if supplements && !dynamic_core {
        assert!(crate::selection::accessibility(&plan));
    }
    assert_eq!(
        linked("tabs/SidebarVisibility.swift"),
        supplements || linked("tabs/TabPresentation.swift")
    );
    assert_eq!(linked("tabs/SidebarContent.swift"), supplements);
    assert_eq!(enabled("exact_sidebar_content"), supplements);
    assert_eq!(linked("tabs/TabPages.swift"), sections || compact);
    assert_eq!(linked("tabs/CompactTabs.swift"), compact);
    assert_eq!(enabled("exact_compact_tabs"), compact);
    assert_eq!(linked("tabs/SeparateTab.swift"), separate);
    assert_eq!(enabled("exact_tab_placement"), separate);
    let custom = dynamic_core || source.contains("sidebar-adaptable customizable");
    assert_eq!(linked("tabs/CustomizableTabs.swift"), custom);
    assert_eq!(enabled("exact_tab_customization"), custom);
    let routed = plan.router.is_some() || dynamic_core;
    (
        linked("tabs/TabBarHost.swift"),
        linked("tabs/InertTabs.swift"),
        hooks.native_tab_bar && crate::selection::tab_fade(&plan, routed, dynamic_core),
    )
}

#[test]
fn native_tabs_link_only_the_behavior_the_list_uses() {
    let selects = |source: &str, dynamic| check(source, dynamic, None);
    let editable = include_str!("../../../../apps/apple-tabs/custom-v1.contract");
    assert!(selects(editable, false).0);
    let compact = include_str!("../../../../apps/duo-lab/compact.contract");
    assert!(selects(compact, false).0);
    assert_eq!(selects(&page(""), false), (true, false, false));
    assert_eq!(selects(&page(""), true), (true, true, true));
    let plain = page("");
    let separate = r#"role="tab" rel="search" tabPlacement="separate""#;
    let search = plain.replace("role=\"tab\"", separate);
    assert_eq!(selects(&search, false), (true, false, false));
    let plan = contract::compile(&plain).unwrap();
    assert!(!crate::selection::tab_fade(&plan, false, true));
    let (prefix, row) = plain.split_once("      row").unwrap();
    let list = format!("        row{}", row.replace("\n", "\n  "));
    let hidden_list = list.replace("tablist\"", "tablist\" display=\"none\"");
    let arms = format!("{prefix}      if nav.tab == \"more\":\n{hidden_list}\n      else:\n{list}");
    assert_eq!(selects(&arms, false), (true, false, true));
    let container = format!(
        "        column display=\"none\":\n  {}",
        list.replace("\n", "\n  ")
    );
    let wrapped = arms.replace(&hidden_list, &container);
    assert_eq!(selects(&wrapped, false), (true, false, true));
    assert_eq!(
        selects(&page(r#" display="none""#), false),
        (true, false, false)
    );
    let inert = page(r#" inert=(nav.tab == "more")"#);
    assert_eq!(selects(&inert, false), (true, true, false));
    let drawn = page(r#" appearance="none" inert=true"#);
    assert_eq!(selects(&drawn, false), (false, false, false));
    let hidden = page(r#" display=(nav.tab == "more" ? "none" : "flex")"#);
    assert_eq!(selects(&hidden, false), (true, false, true));
}

#[test]
fn sidebar_content_links_each_slot_and_its_accessibility_presenter() {
    let favorites = include_str!("../../../../apps/duo-lab/favorites.contract");
    assert!(check(favorites, false, Some(true)).0);
    let groups = favorites
        .replace("header testId", "column testId")
        .replace("footer testId", "column testId")
        .replace(r#"toolbarPlacement="bottom""#, "");
    assert!(check(&groups, false, Some(false)).0);
    let adaptive = page(r#" toolbarPlacement="sidebar-adaptable""#)
        .replace(r#" aria-selected=(nav.tab == tab)"#, "");
    for (slot, linked) in [
        ("header", true),
        ("footer", true),
        (r#"row role="toolbar" toolbarPlacement="bottom""#, true),
        (
            r#"row role="toolbar" toolbarPlacement=(nav.tab == "home" ? "bottom" : "")"#,
            true,
        ),
        (r#"row toolbarPlacement="bottom""#, false),
    ] {
        let source = adaptive.replace(
            r#"text "Home""#,
            &format!(
                "column toolbarPlacement=\"sidebar\":\n        {slot}:\n          text \"Home\""
            ),
        );
        assert!(check(&source, false, Some(linked)).0);
    }
    let component = adaptive.replace(
        r#"text "Home""#,
        r#"column toolbarPlacement=(nav.tab == "home" ? "sidebar" : ""):
        Profile()"#,
    ) + r#"
component Profile:
  view:
    header:
      text "Home"
"#;
    assert!(check(&component, false, Some(true)).0);
}
