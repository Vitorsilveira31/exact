//! A mounted page that changes the presentation it requests, with no router write.
use super::*;

const PAGES: &str = r#"type Window = { width: number, height: number }
routes nav:
  home "/":
    edit "/edit"
component App:
  resource viewport = exactViewport() as shape Window
  state sheet = false
  state noted = true
  action open:
    nav = push(nav, "/edit")
  action turn:
    sheet = !sheet
  action note:
    noted = !noted
  action back:
    nav = back(nav)
  view:
    main ROOT width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}`:
            button "Open" press=open testId="open"
        else:
          column navigationKey=`${e.id}` navigationPresentation=(REQUEST ? "modal" : "push") testId="edit":
            button "Turn" press=turn testId="turn"
            button "Note" press=note testId="note"
            if noted:
              text "Noted"
"#;

fn opened(root: &str, request: &str) -> Host {
    let source = PAGES.replace("ROOT", root).replace("REQUEST", request);
    let (mut h, _) = host(&contract::compile(&source).unwrap());
    h.apply(&Op::Press("open"));
    h.apply(&Op::Present);
    h
}

/// The entry of the page opened last.
fn shown(h: &Host) -> Entry {
    let entries = h.scene.entries().into_iter().map(|(entry, _)| *entry);
    entries.max_by_key(|entry| entry.visit).unwrap()
}

#[test]
fn a_page_that_changes_its_request_changes_its_entry_in_the_same_turn() {
    let mut h = opened(r#"navigationBack="back""#, "sheet");
    for sheet in [false, true, false, true] {
        let entry = shown(&h);
        let expected = [Presentation::Push, Presentation::Sheet][usize::from(sheet)];
        assert_eq!(entry.presentation, expected as u32);
        assert_eq!(entry.modal_group != 0, sheet);
        if sheet {
            h.engine
                .set_modal_container_bounds(entry.modal_group, 300., 200.);
            h.apply(&Op::Present);
        }
        let edit = h.node("edit");
        assert_eq!(h.scene.item(edit).unwrap().node.width == 300., sheet);

        // A turn that removes or adds a node, and changes no request, projects no entry.
        h.apply(&Op::Press("note"));
        assert!(!h.engine.view.status.routed());
        h.apply(&Op::Present);

        h.apply(&Op::Press("turn"));
        assert!(h.engine.view.status.routed());
        h.apply(&Op::Present);
    }
}

#[test]
fn a_page_outside_a_navigation_root_stays_in_place() {
    let mut h = opened("", "sheet");
    for _ in 0..2 {
        assert_eq!(shown(&h).presentation, Presentation::Push as u32);
        h.apply(&Op::Press("turn"));
        assert!(!h.engine.view.status.routed());
        h.apply(&Op::Present);
    }
}

#[test]
fn a_request_that_reads_the_viewport_follows_a_resize() {
    let mut h = opened(r#"navigationBack="back""#, "viewport.width >= 500");
    // Every width here is in one width class.
    for (width, sheet) in [(560., true), (540., true), (400., false)] {
        h.apply(&Op::Resize(width));
        h.apply(&Op::Present);
        assert_eq!(shown(&h).modal_group != 0, sheet, "{width}");
    }
}

#[cfg(all(exact_native, not(any(exact_android_canvas, exact_host_appkit))))]
#[test]
fn keyed_modal_page_measures_its_own_detent_inside_the_sheet() {
    for (stop, height) in [("fit-content", 140.), ("large", 700.)] {
        let source = PAGES
            .replace("ROOT", r#"navigationBack="back""#)
            .replace(
                r#"(REQUEST ? "modal" : "push")"#,
                &format!(r#""modal" navigationDetent="{stop}" position="absolute" inset=0"#),
            )
            .replace("button \"Turn\"", "button \"Turn\" height=60")
            .replace("button \"Note\"", "button \"Note\" height=80")
            .replace("state noted = true", "state noted = false");
        let plan = contract::compile(&source).unwrap();
        let (mut h, _) = host(&plan);
        h.apply(&Op::Press("open"));
        h.apply(&Op::Present);
        let entry = shown(&h);
        assert_eq!(entry.presentation, Presentation::Sheet as u32);
        let site = h.scene.row::<exact_scene::Site>(entry.node).unwrap().0.site;
        assert_eq!(
            exact_core_plan::literal_text(
                &plan,
                &plan.node(exact_plan::NodesId(site)),
                exact_schema::PropId::NavigationDetent
            ),
            Some(stop)
        );
        for width in [320., 360.] {
            h.engine
                .set_modal_container_bounds(entry.modal_group, width, 700.);
            h.apply(&Op::Present);
            let page = h.scene.item(entry.node).unwrap().node;
            assert_eq!((page.width, page.height), (width, height), "{stop}");
        }
    }
}
