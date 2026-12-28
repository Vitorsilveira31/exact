//! Routes, their panes and visits through the expansion of components.
use crate::ast::Expr;

/// A tab panel's contents are one arm (LLP 1075.003 §9.14) in typed
/// expansion as in ordinary: a role passed as a typed prop reaches the
/// element ascribed, and is still the literal `"tabpanel"`.
#[test]
fn a_tab_panel_is_one_arm_in_both_expansions() {
    use crate::Node;
    let src = "routes nav
  tab a \"/\"
  tab b \"/b\"

component App
  view
    main navigationKey=`${top(nav).id}` navigationBack=\"back\"
      for t in nav.tabs key=t.name
        Panel(kind=\"tabpanel\", name=t.name)

component Panel
  props
    kind: string
    name: string
  view
    column role=kind id=`panel-${name}`
      Editor()

component Editor
  state draft = \"\"
  view
    text draft
    Label()

component Label
  view
    text \"edit\"
";
    for role in [
        r#""tabpanel""#,
        r#"`tab${"panel"}`"#,
        r#"`${"tab"}pa${"nel"}`"#,
    ] {
        let source = src.replace(r#""tabpanel""#, role);
        let file = crate::parse(&source).unwrap();
        let plain = super::expand(&file).unwrap();
        let (typed, errors) = super::expand_typed(&file);
        assert!(errors.is_empty(), "{errors:?}");
        let checked = super::Expanded {
            decided_arms: true,
            ..Default::default()
        };
        let (app, bodies, errors) =
            super::expand_selective_sites(&file, &["Editor".into()].into(), None, false, &checked);
        assert!(errors.is_empty(), "{errors:?}");
        assert_eq!(app.root.name, "App");
        assert_eq!(app.root.states[0].name, "nav");
        assert!(
            matches!(&bodies[2].view[1], Node::Element { tag, instance: 1, .. } if tag == "text")
        );

        fn whens(nodes: &[Node]) -> usize {
            Node::walk(nodes)
                .filter(|n| matches!(n, Node::When { .. }))
                .count()
        }
        assert_eq!(whens(&plain.root.view), 1);
        assert_eq!(whens(&typed.root.view), 1);
        let implicit = source.replace(r#" navigationBack="back""#, "");
        let implicit = crate::parse(&implicit).unwrap();
        let (implicit, errors) = super::expand_typed(&implicit);
        assert!(errors.is_empty(), "{errors:?}");
        assert_eq!(whens(&implicit.root.view), 1);
        assert_eq!(implicit.owners, plain.owners);
        assert_eq!(plain.owners, typed.owners);
        assert!(matches!(
            plain.owners.last(),
            Some(super::Owner::Arm { arm: 0, .. })
        ));
    }
    let dynamic = src.replace(r#""tabpanel""#, "`tab${t.name}`");
    let expanded = super::expand(&crate::parse(&dynamic).unwrap()).unwrap();
    assert!(!Node::walk(&expanded.root.view).any(|n| matches!(n, Node::When { .. })));
}

#[test]
fn only_a_visit_in_the_routers_tab_stack_declares_a_sheet() {
    let source = r#"
routes nav:
  tab feed "/":
    edit "/edit"
  tab search "/search"
component App:
  view:
    main navigationKey=`${top(nav).id}`:
      for tab in nav.tabs key=tab.name:
        column role="tabpanel" id=`panel-${tab.name}`:
          for visit in tab.stack key=visit.id:
            if visit.name == "edit":
              column navigationKey=`${visit.id}` navigationPresentation="modal"
"#;
    let presentation = |src: &str| {
        crate::parse(src).unwrap().routes.unwrap().rows[1]
            .presentation
            .clone()
    };
    assert_eq!(presentation(source).as_deref(), Some("modal"));
    for src in [
        source.replace("nav.tabs", "data.tabs"),
        source.replace("tabpanel", "group"),
        source.replace("tab.stack", "data.stack"),
        source.replace("key=visit.id", "key=visit.name"),
        source.replace("`${visit.id}`", "`${tab.name}`"),
    ] {
        assert_eq!(presentation(&src), None, "{src}");
    }
}

#[test]
fn a_route_and_its_pane_can_both_ask_for_the_inspector() {
    let source = r#"
routes nav:
  home "/":
    info "/info" inspector
component App:
  view:
    main navigationKey=`${top(nav).id}`:
      for visit in stack(nav) key=visit.id:
        if visit.name == "info":
          column navigationKey=`${visit.id}` navigationPresentation="modal" navigationInspector=true
"#;
    for route in ["inspector", "modal", ""] {
        let file = crate::parse(&source.replace("inspector\n", &format!("{route}\n"))).unwrap();
        let info = &file.routes.as_ref().unwrap().rows[1];
        assert_eq!(info.presentation.as_deref(), Some("inspector"), "{route}");
        let app = super::expand(&file).unwrap();
        let left = crate::Node::walk(&app.root.view).any(|node| {
            matches!(node, crate::Node::Element { attrs, .. }
                if attrs.iter().any(|a| a.name == "navigationInspector"))
        });
        assert!(!left, "{route}");
    }
}

#[test]
fn only_the_outlet_panel_owns_a_lazy_arm() {
    use crate::Node;
    let file = crate::parse(
        r#"routes nav:
  tab home "/" Screen
  tab saved "/saved" Screen
component App:
  view:
    main:
      outlet
component Screen:
  view:
    column:
      column role="tabpanel":
        text "Local"
"#,
    )
    .unwrap();
    let app = super::expand(&file).unwrap();
    let panels: Vec<_> = Node::walk(&app.root.view)
        .filter_map(|node| match node {
            Node::Element {
                attrs, children, ..
            } if attrs.iter().any(|a| a.name == "role") => Some(matches!(
                children.as_slice(),
                [Node::When {
                    cond: Expr::Bool(true, _),
                    ..
                }]
            )),
            _ => None,
        })
        .collect();
    assert_eq!(panels, [true, false, false]);
}

#[test]
fn route_screens_and_their_subsections_refuse_visit_owned_pages() {
    for screen in ["Screen", "Feed"] {
        let file = crate::parse(&format!(
            r#"routes nav:
  home "/" {screen}
component App:
  view:
    outlet
component Screen:
  view:
    Feed()
component Feed:
  resource rows = fetch(cursor)
    pages cursor: string
    next page => some(page)
    limit 3
    as shape string
  view:
    text rows.length.toString()
"#
        ))
        .unwrap();
        let error = super::expand(&file).unwrap_err();
        assert_eq!(error.id, "syntax-resource-pages-for", "{screen}: {error}");
        assert_eq!(
            error.span,
            file.components.last().unwrap().resources[0].span
        );
    }
}

#[test]
fn a_refused_visit_request_keeps_no_partial_inputs() {
    let file = crate::parse(
        r#"routes nav:
  search "/" Search
component App:
  view:
    main:
      outlet
component Search:
  state query = ""
  resource first = read() as shape string
  resource hits = lookup(query, first) as shape string
  view:
    text hits
"#,
    )
    .unwrap();
    let (expanded, errors) = super::expand_typed(&file);
    assert_eq!(errors.len(), 1, "{errors:?}");
    assert_eq!(errors[0].id, "syntax-child-request-state");
    assert!(
        expanded.visit_inputs.is_empty(),
        "{:?}",
        expanded.visit_inputs
    );
}
