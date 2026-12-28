//! What a header, its search field and an inspector link.
use super::*;

#[test]
fn bar_faces_need_both_native_chrome_and_box_paint() {
    for (chrome, appearance, selected) in [
        (false, false, false),
        (true, false, false),
        (false, true, false),
        (true, true, true),
    ] {
        let mut hooks = SwiftHooks {
            appearance,
            ..Default::default()
        };
        let mut sources = vec![];
        hooks.select_chrome_badges(chrome, &mut sources);
        let mut out = String::new();
        hooks.emit(&mut out);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("ChromeBadge.swift")),
            selected
        );
        for name in ["func projectChromeBadge(", "func refreshChromeBadges("] {
            assert_eq!(out.contains(name), !selected);
        }
    }
}

#[test]
fn only_header_candidates_link_pinning() {
    for (style, selected) in [
        ("", false),
        (r#"position="relative" top=0"#, false),
        (r#"position="sticky" top=0"#, true),
        (r#"position=(pin ? "sticky" : "static") top=0"#, true),
    ] {
        let plan = contract::compile(&format!(
            r#"
component App:
  state pin = true
  view:
    list listStyle="inset-grouped":
      section:
        header {style}:
          text "Title"
        row:
          text "First"
"#
        ))
        .unwrap();
        let hooks = SwiftHooks {
            appearance: true,
            pinned_headers: crate::selection::pinned_headers(&plan),
            ..Default::default()
        };
        let mut out = String::new();
        hooks.emit(&mut out);
        assert_eq!(
            out.contains("SceneScrollBase = SectionScroll"),
            selected,
            "{style}"
        );
        assert_eq!(
            out.contains("func applySectionHeaders"),
            !selected,
            "{style}"
        );
    }
}

#[test]
fn header_search_selects_the_uikit_editor_only_for_routed_search_fields() {
    let body = contract::compile(
        r#"
routes nav:
  home "/"
component App:
  view:
    main navigationBack="back":
      input type="search" aria-label="Filter"
"#,
    )
    .unwrap();
    assert!(!crate::selection::header_search(&body));
    assert!(!super::super::owner_policy(&body).owner_keyboard);
    for (routes, kind, selected) in [
        ("", "search", false),
        ("routes nav:\n  home \"/\"\n", "text", false),
        ("routes nav:\n  home \"/\"\n", "search", true),
    ] {
        let plan = contract::compile(&format!(
            "{routes}component App:\n  view:\n    main:\n      header:\n        input type=\"{kind}\" aria-label=\"Find\"\n"
        )).unwrap();
        let mut sources = vec![];
        let mut links = String::new();
        let mut hooks = SwiftHooks {
            field: true,
            window_host: true,
            ..Default::default()
        };
        hooks.select_editors(crate::selection::header_search(&plan), true, &mut sources);
        hooks.emit(&mut links);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("HeaderSearch.swift")),
            selected
        );
        assert_eq!(links.contains("func prepareHeaderSearch("), !selected);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("SearchFont.swift")),
            selected
        );
        assert_eq!(links.contains("func preserveSearchFont("), !selected);
        let stack = contract::compile(&format!(
            "routes nav:\n  home \"/\"\ncomponent App:\n  view:\n    main navigationBack=\"back\":\n      header:\n        input type=\"{kind}\" aria-label=\"Find\"\n"
        )).unwrap();
        let policy = super::super::owner_policy(&stack);
        assert_eq!(
            policy.owner_keyboard && policy.keep_height,
            kind == "search"
        );
    }
}

#[test]
fn detail_search_links_the_result_controller_only_when_requested() {
    for (request, selected) in [("", false), ("searchResultsPlacement=\"detail\"", true)] {
        let plan = contract::compile(&format!(
            r#"
routes nav:
  home "/"
component App:
  view:
    main navigationBack="back":
      header:
        input type="search" aria-label="Find" aria-controls="matches" {request}
      column id="matches":
        text "Results"
"#
        ))
        .unwrap();
        let mut hooks = SwiftHooks {
            owner: super::super::owner_policy(&plan),
            field: true,
            window_host: true,
            ..Default::default()
        };
        let mut sources = Vec::new();
        hooks.select_editors(crate::selection::header_search(&plan), true, &mut sources);
        let mut links = String::new();
        hooks.emit(&mut links);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("SearchResults.swift")),
            selected
        );
        assert_eq!(links.contains("func resultParent("), !selected);
        assert!(links.contains("func usesOwnerKeyboard("));
    }
}

#[test]
fn inspector_adds_a_split_container_and_owner_sampling_only_when_requested() {
    for (attr, split, selected) in [
        ("", true, false),
        ("navigationInspector=true", true, true),
        ("navigationInspector=true", false, false),
    ] {
        let source = format!(
            r#"
routes nav:
  home "/":
    detail "/detail"
    info "/info" detents="large"
component App:
  view:
    main navigationBack="back" navigationKey=`${{top(nav).id}}`:
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${{e.id}}` navigationSplit="split":
            text "Home"
        if e.name == "info":
          column navigationKey=`${{e.id}}` navigationPresentation="modal" {attr}:
            text "Info"
"#
        );
        let source = match split {
            true => source,
            false => source.replace(r#" navigationSplit="split""#, ""),
        };
        let plan = contract::compile(&source).unwrap();
        assert_eq!(plan.route_splits.len(), usize::from(split));
        assert_eq!(
            super::super::window_hooks::route_detent_specs(&plan),
            [(3, vec!["large".to_string()])]
        );
        assert_eq!(plan.route_inspectors.len(), usize::from(!attr.is_empty()));
        if !attr.is_empty() {
            assert_eq!(plan.route_inspectors[0].route.0, 2);
        }
        let invalid = source.replace(r#"detents="large""#, r#"detents="bogus""#);
        assert_eq!(contract::compile(&invalid).unwrap_err().id, "route-detents");
        let implicit = source.replace(r#" detents="large""#, "");
        let default_plan = contract::compile(&implicit).unwrap();
        assert!(super::super::window_hooks::route_detent_specs(&default_plan).is_empty());
        let mut hooks = SwiftHooks {
            owner: super::super::owner_policy(&plan),
            window_host: true,
            ..Default::default()
        };
        let mut sources = Vec::new();
        hooks.select_editors(false, false, &mut sources);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("Inspector.swift")),
            selected
        );
        assert_eq!(hooks.owner.enabled && hooks.owner.owner_keyboard, selected);
        for (chrome, appearance) in [(true, true), (true, false), (false, true)] {
            let mut sources = Vec::new();
            hooks.appearance = appearance;
            hooks.select_chrome_badges(chrome, &mut sources);
            assert_eq!(
                sources.iter().any(|p| p.ends_with("InspectorPaint.swift")),
                selected && chrome && appearance
            );
        }
    }
}
