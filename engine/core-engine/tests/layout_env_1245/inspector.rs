use super::*;

const SOURCE: &str = r#"
routes nav:
  home "/":
    detail "/detail"
    info "/info"
component App:
  state segment = "Map"
  action follow(url: string):
    nav = push(nav, url)
  action pop:
    nav = back(nav)
  action selectActivities:
    segment = "Activities"
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" navigate=follow width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}` navigationSplit="split" testId="sidebar" position="absolute" inset=0:
            header:
              h2 "Library"
            link href="/detail" height=64:
              text "Open landmark"
        if e.name == "detail":
          column navigationKey=`${e.id}` testId="detail" position="absolute" inset=0:
            header:
              h2 "Landmark"
            link href="/info" height=64:
              text "Show Info"
            text "Mountain trail"
        if e.name == "info":
          for l in ["one"] key=l:
            column navigationKey=`${e.id}` navigationPresentation="modal" navigationInspector=true testId="info" position="absolute" inset=0 display="flex" flex-direction="column":
              text "Information"
              button "Close" press=pop
              button "Show activities" press=selectActivities
              text segment
              column flex=1
              text "End of information"
"#;

#[test]
fn keyed_info_is_a_sheet_until_the_host_attaches_it() {
    let plan = compile(SOURCE);
    assert_eq!(
        plan.routes[2].presentation,
        exact_plan::RoutePresentation::Sheet
    );
    assert_eq!(plan.route_inspectors.len(), 1);
    assert_eq!(plan.route_inspectors[0].route.0, 2);
    assert!(!plan.uses_frames_format());
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(1024., 810.).viewport())).unwrap();
    engine.open("/info").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let id = node_id(&mut engine, "info");
    let row = scene
        .entries()
        .into_iter()
        .find(|(e, _)| e.node == id)
        .unwrap()
        .0;
    assert_ne!(row.modal_group, 0);
    assert!(!scene.inert(id));
    assert!(scene.inert(node_id(&mut engine, "sidebar")));
}

#[test]
fn keyed_info_declined_by_an_expanded_host_keeps_the_sheet_until_back() {
    let plan = compile(
        &SOURCE
            .replace("    info \"/info\"", "      info \"/detail/info\"")
            .replace("href=\"/info", "href=\"/detail/info"),
    );
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(390., 810.).viewport())).unwrap();
    engine.open("/detail/info").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let id = node_id(&mut engine, "info");
    let detail = node_id(&mut engine, "detail");
    assert_eq!(
        engine.resize_with_sample(sample_at(1024., 810.)),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    let owner = ContentOwnerId {
        node: id,
        generation: scene.item(id).unwrap().node.generation,
    };
    let row = scene
        .entries()
        .into_iter()
        .find(|(e, _)| e.node == id)
        .unwrap()
        .0;
    assert_ne!(row.modal_group, 0);
    assert_eq!(
        engine.attach_inspector(row.visit, owner, false),
        Verdict::Idle
    );
    assert!(scene.inert(detail) && !scene.inert(id));
    assert_eq!(engine.post(exact_engine_api::Event::Back), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(engine.url(), "/detail");
    assert!(!scene.inert(detail));
}

#[test]
fn keyed_info_attaches_only_to_its_live_detail_and_back_commits_once() {
    use exact_engine_api::Event;
    let src = SOURCE
        .replace("    info \"/info\"", "      info \"/detail/info\"")
        .replace("href=\"/info", "href=\"/detail/info");
    let plan = compile(&src);
    for action in ["back", "close", "compact", "fold", "reopen"] {
        let mut engine =
            CoreEngine::new(&plan, 1, host(sample_at(1024., 810.).viewport())).unwrap();
        engine.open("/detail/info").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let id = node_id(&mut engine, "info");
        let detail = node_id(&mut engine, "detail");
        let owner = ContentOwnerId {
            node: id,
            generation: scene.item(id).unwrap().node.generation,
        };
        let visit = scene
            .entries()
            .into_iter()
            .find(|(e, _)| e.node == id)
            .unwrap()
            .0
            .visit;
        assert!(scene.inert(detail));
        let stale = ContentOwnerId {
            generation: owner.generation + 1,
            ..owner
        };
        assert_eq!(engine.attach_inspector(visit, stale, true), Verdict::Idle);
        assert_eq!(
            engine.attach_inspector(visit + 1, owner, true),
            Verdict::Idle
        );
        assert_eq!(
            engine.attach_inspector(visit, owner, true),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert!(!scene.inert(detail) && !scene.inert(id));
        assert_eq!(engine.attach_inspector(visit, owner, true), Verdict::Idle);
        assert!(engine.take_revision().unwrap().is_none());
        if matches!(action, "fold" | "reopen") {
            assert_eq!(
                engine.resize_with_sample(sample_at(390., 810.)),
                Verdict::Accepted
            );
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(node_id(&mut engine, "info"), id);
            assert_eq!(scene.item(id).unwrap().node.generation, owner.generation);
            assert!(scene.inert(detail));
            assert_eq!(engine.attach_inspector(visit, owner, true), Verdict::Idle);
            if action == "reopen" {
                assert_eq!(
                    engine.resize_with_sample(sample_at(1024., 810.)),
                    Verdict::Accepted
                );
                sync_snapshot(&mut engine, &mut scene);
                assert_eq!(
                    engine.attach_inspector(visit, owner, true),
                    Verdict::Accepted
                );
                sync_snapshot(&mut engine, &mut scene);
                assert!(!scene.inert(detail));
            }
        }
        if action == "compact" {
            assert_eq!(
                engine.attach_inspector(visit, owner, false),
                Verdict::Accepted
            );
            sync_snapshot(&mut engine, &mut scene);
            assert!(scene.inert(detail));
        }
        let event = if action == "close" {
            Event::DismissModal {
                modal_root_visit: visit,
            }
        } else {
            Event::Back
        };
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(
            engine.url(),
            if matches!(action, "back" | "reopen") {
                "/"
            } else {
                "/detail"
            }
        );
        assert_eq!(engine.attach_inspector(visit, owner, true), Verdict::Idle);
    }
}

#[cfg(exact_native)]
#[test]
fn only_an_unpainted_sheet_can_yield_its_background_to_uikit() {
    for (fill, implicit) in [("", 1), (r#"background-color="Canvas""#, 0)] {
        let source = SOURCE
            .replace("navigationInspector=true", fill)
            .replace("navigationSplit=\"split\"", "")
            .replace(
                "  action pop:",
                "  action next:\n    nav = push(nav, \"/detail\")\n  action pop:",
            )
            .replace(
                "text \"Information\"",
                "button \"Next\" testId=\"next\" press=next",
            );
        let plan = compile(&source);
        let mut engine = CoreEngine::new(&plan, 1, host(sample_at(390., 810.).viewport())).unwrap();
        engine.open("/info").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let info = node_id(&mut engine, "info");
        let row = scene.row::<exact_scene::Chrome>(info).unwrap().0;
        assert_eq!(row.implicit_backgrounds, implicit, "{fill}");
        press(&mut engine, &mut scene, "next");
        let detail = node_id(&mut engine, "detail");
        let child = scene
            .entries()
            .into_iter()
            .find(|(e, _)| e.node == detail)
            .unwrap()
            .0;
        assert_ne!(child.modal_group, 0);
        assert_eq!(child.presentation, exact_scene::Presentation::Push as u32);
        assert_eq!(
            scene
                .row::<exact_scene::Chrome>(detail)
                .unwrap()
                .0
                .implicit_backgrounds,
            1
        );
    }
}

#[test]
fn keyed_modal_without_an_inspector_is_an_ordinary_sheet() {
    use exact_plan::RoutePresentation::{FullScreen, Push, Sheet};

    let source = SOURCE.replace("navigationInspector=true", "");
    for src in [
        source.clone(),
        source.replace("          for l in [\"one\"] key=l:\n", ""),
    ] {
        let plan = compile(&src);
        assert_eq!(plan.routes[2].presentation, Sheet);
        assert!(plan.route_inspectors.is_empty());
        assert_eq!(plan.routes[1].presentation, Push);
    }
    for (src, expected) in [
        (
            source.replace(
                "navigationKey=`${e.id}` navigationPresentation",
                "navigationKey=\"info\" navigationPresentation",
            ),
            Push,
        ),
        (source.replace("navigationPresentation=\"modal\"", ""), Push),
        (
            source.replace("info \"/info\"", "info \"/info\" fullscreen"),
            FullScreen,
        ),
    ] {
        assert_eq!(compile(&src).routes[2].presentation, expected);
    }
}

#[test]
fn keyed_modal_follows_the_selected_tab_until_cancel() {
    let source = r#"
routes nav:
  tab home "/":
    rename "/rename"
  tab other "/other"

component App:
  action open:
    nav = push(nav, "/rename")
  action pick(name: string):
    nav = select(nav, name)
  action back:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%" viewport-fit="cover":
      column position="relative" flex=1:
        for t in nav.tabs key=t.name:
          column role="tabpanel" id=`panel-${t.name}` position="absolute" inset=0:
            for e in t.stack key=e.id:
              if e.name == "home":
                column navigationKey=`${e.id}` position="absolute" inset=0:
                  button "Open modal" press=open testId="rename"
              elif e.name == "rename":
                column navigationKey=`${e.id}` navigationBar="none" navigationPresentation="modal" position="absolute" inset=0 testId="sheet":
                  button "Cancel" press=back testId="cancel"
              else:
                column navigationKey=`${e.id}` position="absolute" inset=0:
                  text "Other"
      row role="tablist":
        button "Home" role="tab" aria-controls="panel-home" aria-selected=(nav.tab == "home") press=pick("home") testId="home"
        button "Other" role="tab" aria-controls="panel-other" aria-selected=(nav.tab == "other") press=pick("other")
"#;
    let plan = compile(source);
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    press(&mut engine, &mut scene, "rename");
    assert_eq!(engine.url(), "/rename");
    let sheet = node_id(&mut engine, "sheet");
    let entry = |scene: &Snapshot| {
        scene
            .entries()
            .into_iter()
            .find(|(e, _)| e.node == sheet)
            .unwrap()
            .0
    };
    let modal = entry(&scene);
    assert_eq!(modal.presentation, exact_scene::Presentation::Sheet as u32);
    assert_eq!(modal.modal_group, modal.visit as u32 + 1);
    assert_eq!(
        engine.set_modal_container_bounds(modal.modal_group, 360., 420.),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(
        node_frame(&mut engine, &scene, "sheet"),
        (0., 0., 360., 420.)
    );

    #[cfg(exact_native)]
    {
        assert_ne!(modal.presented_stack, 0);
        assert!(scene.inert(node_id(&mut engine, "rename")));
        engine.open("/other").unwrap();
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(entry(&scene).presented_stack, 0);
        assert!(scene.inert(sheet));
        press(&mut engine, &mut scene, "home");
        assert_eq!(engine.url(), "/rename");
        assert_eq!(entry(&scene).modal_group, modal.modal_group);
        assert_eq!(entry(&scene).presented_stack, modal.presented_stack);
    }
    assert!(!scene.inert(node_id(&mut engine, "cancel")));
    press(&mut engine, &mut scene, "cancel");
    assert_eq!(engine.url(), "/");
    assert!(scene.entries().iter().all(|(e, _)| e.modal_group == 0));
    #[cfg(exact_native)]
    assert!(!scene.inert(node_id(&mut engine, "rename")));
}

#[path = "keyed_info.rs"]
mod keyed_info;

#[cfg(exact_native)]
#[test]
fn inspector_defaults_preserve_authored_route_and_list_colors() {
    const DEFAULTS: &str = r#"
style Page:
  background-color="-exact-grouped-background"
style ListGround:
  background-color="light-dark(#f2f2f7, #000000)"
"#;
    let grouped = SOURCE
        .replace("    info \"/info\"", "      info \"/detail/info\"")
        .replace("href=\"/info", "href=\"/detail/info")
        .replace("component App:", &format!("{DEFAULTS}\ncomponent App:"))
        .replace(
            "navigationInspector=true",
            "navigationInspector=true navigationScroll=\"form\"",
        )
        .replace(
            "              column flex=1",
            r#"              list id="form" listStyle="inset-grouped" flex=1 testId="form":
                section:
                  text "Map""#,
        );
    for (page, list, expected) in [
        ("", "", 3),
        (r#"background-color="-exact-grouped-background""#, "", 2),
        ("class=Page", "", 2),
        ("", r#"background-color="light-dark(#f2f2f7, #000000)""#, 1),
        ("", "class=ListGround", 1),
        ("class=Page", "class=ListGround", 0),
        (
            r##"background-color=(segment == "Map" ? "#ffeecc" : "#ffaaaa")"##,
            "",
            2,
        ),
    ] {
        let source = grouped
            .replace(
                "navigationInspector=true",
                &format!("navigationInspector=true {page}"),
            )
            .replace("list id=", &format!("list {list} id="));
        let plan = compile(&source);
        let mut engine =
            CoreEngine::new(&plan, 1, host(sample_at(1024., 810.).viewport())).unwrap();
        engine.open("/detail/info").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let info = node_id(&mut engine, "info");
        let list_id = node_id(&mut engine, "form");
        let row = &scene.row::<exact_scene::Chrome>(info).unwrap().0;
        assert_eq!(row.scroll, list_id);
        assert!(scene.row::<exact_scene::Paint>(info).is_some());
        assert!(scene.row::<exact_scene::Paint>(list_id).is_some());
        assert_eq!(row.implicit_backgrounds, expected, "{page} / {list}");
        assert_eq!(
            engine.resize_with_sample(sample_at(390., 810.)),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        let sheet = scene.row::<exact_scene::Chrome>(info).unwrap().0;
        assert_eq!(
            sheet.implicit_backgrounds, expected,
            "sheet {page} / {list}"
        );
    }
}

#[cfg(exact_native)]
#[test]
fn implicit_fills_follow_the_named_scroll_and_the_live_inspector_pair() {
    let source = SOURCE
        .replace("    info \"/info\"", "      info \"/detail/info\"")
        .replace("href=\"/info", "href=\"/detail/info")
        .replace("navigationInspector=true", "navigationInspector=true navigationScroll=\"form\"")
        .replace("press=selectActivities", "press=selectActivities testId=\"change\"")
        .replace("              column flex=1", r#"              if segment == "Map":
                list id="form" listStyle="inset-grouped" flex=1 testId="map":
                  section:
                    text "Map"
              else:
                list id="form" listStyle="inset-grouped" background-color="red" flex=1 testId="activities":
                  section:
                    text "Activities""#);
    for inspector in [true, false] {
        let plan = compile(&source.replace(
            "navigationInspector=true",
            if inspector {
                "navigationInspector=true"
            } else {
                ""
            },
        ));
        let mut engine =
            CoreEngine::new(&plan, 1, host(sample_at(1024., 810.).viewport())).unwrap();
        engine.open("/detail/info").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let info = node_id(&mut engine, "info");
        let check = |scene: &Snapshot, scroll, expected| {
            let row = scene.row::<exact_scene::Chrome>(info).unwrap().0;
            assert_eq!(row.scroll, scroll);
            assert_eq!(row.implicit_backgrounds, expected);
        };
        check(&scene, node_id(&mut engine, "map"), 3);
        let node = node_id(&mut engine, "change");
        assert_eq!(
            engine.post(exact_engine_api::Event::Press { node }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        check(&scene, node_id(&mut engine, "activities"), 1);
        for width in [390., 1024.] {
            assert_eq!(
                engine.resize_with_sample(sample_at(width, 810.)),
                Verdict::Accepted
            );
            sync_snapshot(&mut engine, &mut scene);
            check(&scene, node_id(&mut engine, "activities"), 1);
        }
    }
}

#[cfg(exact_native)]
#[test]
fn split_defaults_follow_the_primary_list_without_an_inspector() {
    let base = SOURCE
        .replace("navigationInspector=true", "")
        .replace(
            "navigationSplit=\"split\"",
            "navigationSplit=\"split\" navigationScroll=\"pages\"",
        )
        .replace(
            r#"            link href="/detail" height=64:
              text "Open landmark""#,
            r#"            list id="pages" listStyle="inset-grouped" flex=1 testId="pages":
              section:
                link href="/detail" height=64:
                  text "Open landmark""#,
        );
    for (page, list, expected) in [
        ("", "", 3),
        (r#"background-color="-exact-grouped-background""#, "", 2),
        ("", r#"background-color="-exact-grouped-background""#, 1),
        ("class=Fill", "class=Fill", 0),
    ] {
        let source = base
            .replace(
                "component App:",
                "style Fill:\n  background-color=\"-exact-grouped-background\"\ncomponent App:",
            )
            .replace("navigationSplit=", &format!("{page} navigationSplit="))
            .replace("listStyle=", &format!("{list} listStyle="));
        let plan = compile(&source);
        assert!(plan.route_inspectors.is_empty());
        let mut engine =
            CoreEngine::new(&plan, 1, host(sample_at(1024., 810.).viewport())).unwrap();
        engine.open("/detail").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let root = node_id(&mut engine, "sidebar");
        let pages = node_id(&mut engine, "pages");
        let row = scene.row::<exact_scene::Chrome>(root).unwrap().0;
        assert_eq!(row.scroll, pages);
        assert_eq!(row.implicit_backgrounds, expected, "{page} / {list}");
        let detail = node_id(&mut engine, "detail");
        assert_eq!(
            scene
                .row::<exact_scene::Chrome>(detail)
                .unwrap()
                .0
                .implicit_backgrounds,
            0
        );
    }
}

#[test]
fn mounted_presentation_controls_both_the_scene_and_the_pane_bounds() {
    use exact_scene::Presentation::{FullScreen, Push, Sheet};
    let source = r#"
routes nav:
  home "/":
    checkout "/checkout" ROUTE
component App:
  view:
    main navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}` testId="storefront":
            text "Store"
        if e.name == "checkout":
          column navigationKey=`${e.id}` navigationPresentation=(e.name == "checkout" ? "REQUEST" : "") position="absolute" inset=0 testId="checkout":
            text "Checkout"
"#;
    for (route, stops, request, width, expected) in [
        ("modal", "large", "fullscreen", 402., FullScreen),
        ("modal-on-compact", "large", "push", 402., Push),
        ("modal-on-compact", "large", "modal", 980., Sheet),
        ("modal", "fit-content,large", "fullscreen", 402., FullScreen),
        ("fullscreen", "", "push", 402., Push),
        ("", "", "modal", 402., Sheet),
        ("", "", "modal", 980., Sheet),
        ("", "", "fullscreen", 402., FullScreen),
        ("", "", "push", 402., Push),
    ] {
        let detents = format!("detents=\"{stops}\"");
        let detents = if stops.is_empty() { "" } else { &detents };
        let plan = compile(
            &source
                .replace("ROUTE", &format!("{route} {detents}"))
                .replace("REQUEST", request),
        );
        let mut engine =
            CoreEngine::new(&plan, 1, host(sample_at(width, 874.).viewport())).unwrap();
        engine.open("/checkout").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let id = node_id(&mut engine, "checkout");
        let entry = scene
            .entries()
            .into_iter()
            .find(|(e, _)| e.node == id)
            .unwrap()
            .0;
        assert_eq!(entry.presentation, expected as u32);
        assert_eq!(entry.modal_group == 0, request == "push");
        assert!(scene.inert(node_id(&mut engine, "storefront")));
        if entry.modal_group != 0 {
            engine.set_modal_container_bounds(entry.modal_group, 320., 600.);
            sync_snapshot(&mut engine, &mut scene);
            let (_, _, w, h) = node_frame(&mut engine, &scene, "checkout");
            assert_eq!((w, h), (320., 600.), "{route} {request} {stops}");
        }
    }
}

#[cfg(exact_native)]
#[test]
fn inspector_sheet_can_extend_the_list_without_giving_up_scroll_clearance() {
    let source = r#"
routes nav
  home "/"
    info "/info"
component App
  action pop
    nav = back(nav)
  view
    main navigationKey=`${top(nav).id}` navigationBack="pop" viewport-fit="cover" interactive-widget="resizes-visual" width="100%" height="100%"
      for e in stack(nav) key=e.id
        if e.name == "info"
          column navigationKey=`${e.id}` navigationPresentation="modal" navigationInspector=true navigationScroll="form" testId="pane" position="absolute" inset=0 display="flex" flex-direction="column" PANE
            column height=81 testId="picker"
            list id="form" testId="form" listStyle="inset-grouped" flex=1 min-height=0 LIST
              section
                column height=750
        else
          column navigationKey=`${e.id}` position="absolute" inset=0
"#;
    let edge = r#"-exact-safe-area-ignore="container bottom""#;
    for (pane, list, height, overlap, reach) in [
        ("", "", 555., 0., 34.),
        (edge, "", 589., 34., 0.),
        ("", edge, 589., 0., 0.),
    ] {
        let plan = compile(&source.replace("PANE", pane).replace("LIST", list));
        let mut engine = CoreEngine::new(&plan, 1, host(sample_at(466., 678.).viewport())).unwrap();
        engine.open("/info").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let owner = mounted(&mut engine, &scene, "pane");
        let report = OwnerSample {
            width: 450.,
            height: 670.,
            cover: 0,
            safe_area: SafeAreaInsets {
                top: 0.,
                right: 76.,
                bottom: 34.,
                left: 0.,
            },
        };
        for (keyboard, expected) in [
            (0., Verdict::Accepted),
            (210., Verdict::Idle),
            (0., Verdict::Idle),
        ] {
            assert_eq!(
                engine.update_controller(owner, report, Some(keyboard), [16., 16.]),
                expected
            );
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(
                node_frame(&mut engine, &scene, "picker"),
                (0., 0., 374., 81.)
            );
            assert_eq!(
                node_frame(&mut engine, &scene, "form"),
                (0., 81., 374., height)
            );
            let form = mounted(&mut engine, &scene, "form");
            let terms = engine
                .scroll_terms(scene.header.revision, form.node)
                .unwrap();
            assert_eq!(terms.overlap.bottom, overlap);
            assert_eq!(terms.reach.bottom, reach);
            assert_eq!(terms.keyboard.bottom, keyboard);
            assert_eq!(engine.local_safe_area(form).unwrap().bottom, 34. - reach);
        }
    }
}

#[test]
fn compact_host_keeps_the_full_detail_without_overriding_authored_breakpoints() {
    let landscape = sample_at(667., 375.);
    let mut compact = landscape;
    compact.preferences |= 1 << 30;
    let mut divided = duo_poses().0;
    divided.preferences |= 1 << 30;
    for (source, expected) in [
        (SOURCE.to_string(), 667.),
        (
            SOURCE
                .replace(r#" navigationSplit="split""#, "")
                .replace(r#"home "/":"#, r#"home "/" split minWidth=600:"#),
            347.,
        ),
    ] {
        let plan = compile(&source);
        let mut engine = CoreEngine::new(&plan, 1, host(landscape.viewport())).unwrap();
        engine.open("/detail").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let id = node_id(&mut engine, "detail");
        for (sample, width) in [
            (landscape, 347.),
            (compact, expected),
            (landscape, 347.),
            (sample_at(375., 667.), 375.),
            (compact, expected),
            (divided, 455.),
            (compact, expected),
        ] {
            assert!(matches!(
                engine.resize_with_sample(sample),
                Verdict::Accepted | Verdict::Idle
            ));
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(node_id(&mut engine, "detail"), id);
            assert_eq!(node_frame(&mut engine, &scene, "detail").2, width);
            assert_eq!(engine.resize_with_sample(sample), Verdict::Idle);
        }
    }
}

#[cfg(exact_native)]
#[test]
fn selected_sheet_stop_belongs_to_the_mounted_visit() {
    use exact_engine_api::Event;
    use exact_scene::{NativeEvent, Target};
    let plan = compile(
        &SOURCE
            .replace(
                "navigationInspector=true",
                "-exact-detent-change=recordStop",
            )
            .replace(
                "  action pop:",
                "  action recordStop(stop: string):\n    segment = stop\n  action pop:",
            )
            .replace("text segment", r#"text segment testId="stop""#)
            .replace(
                r#"info "/info""#,
                r#"info "/info" modal detents="large 300.50""#,
            ),
    );
    let mut engine = grouped::uikit(&plan, host(sample_at(390., 810.).viewport()));
    engine.open("/info").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let root = node_id(&mut engine, "info");
    let visit = scene
        .entries()
        .into_iter()
        .find(|(r, _)| r.node == root)
        .unwrap()
        .0
        .visit;
    for (request, stale, index, expected) in [
        (visit + 1, false, "0", None),
        (visit, true, "1", None),
        (visit, false, "2", None),
        (visit, false, "1", Some("300.50")),
        (visit, false, "0", Some("large")),
    ] {
        let generation = scene.item(root).unwrap().node.generation + u32::from(stale);
        engine.post(Event::Native {
            target: Target::new(scene.header.revision, root, generation),
            kind: NativeEvent::DetentChange,
            request,
            value: index.into(),
        });
        if let Some(word) = expected {
            assert_eq!(engine.run(), Verdict::Accepted);
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(node_text(&mut engine, &scene, "stop"), word);
        } else {
            assert_eq!(engine.run(), Verdict::Dropped);
            assert!(engine.take_revision().unwrap().is_none());
        }
    }
}

#[test]
fn undimmed_requires_the_live_root_and_an_authored_limit() {
    for limit in ["", r#" undimmed="300""#] {
        let plan = compile(&SOURCE.replace("navigationInspector=true", "").replace(
            r#"info "/info""#,
            &format!(r#"info "/info" modal detents="300 large"{limit}"#),
        ));
        let mut engine = CoreEngine::new(&plan, 1, host(sample_at(390., 810.).viewport())).unwrap();
        engine.open("/info").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let root = node_id(&mut engine, "info");
        let base = node_id(&mut engine, "sidebar");
        let owner = ContentOwnerId {
            node: root,
            generation: scene.item(root).unwrap().node.generation,
        };
        let visit = scene
            .entries()
            .into_iter()
            .find(|(r, _)| r.node == root)
            .unwrap()
            .0
            .visit;
        assert!(scene.inert(base));
        assert_eq!(
            engine.set_sheet_interaction(visit + 1, owner, true),
            Verdict::Idle
        );
        assert_eq!(
            engine.set_sheet_interaction(
                visit,
                ContentOwnerId {
                    generation: owner.generation + 1,
                    ..owner
                },
                true
            ),
            Verdict::Idle
        );
        if limit.is_empty() {
            assert_eq!(
                engine.set_sheet_interaction(visit, owner, true),
                Verdict::Idle
            );
            continue;
        }
        assert_eq!(
            engine.set_sheet_interaction(visit, owner, true),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert!(!scene.inert(base) && !scene.inert(root));
        assert_eq!(
            engine.set_sheet_interaction(visit, owner, true),
            Verdict::Idle
        );
        assert_eq!(
            engine.resize_with_sample(sample_at(430., 860.)),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert!(!scene.inert(base));
        assert_eq!(
            engine.set_sheet_interaction(visit, owner, false),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert!(scene.inert(base) && !scene.inert(root));
    }
}

#[cfg(exact_native)]
#[test]
fn requested_sheet_stop_is_scoped_to_the_declared_route_and_survives_edits() {
    let source = r#"
routes nav:
  home "/":
    detail "/detail" modal detents="large 300"
component App:
  state stop = "300"
  state serial = 0
  state count = 0
  action choose(value: string):
    stop = value
    serial = serial + 1
  action bump:
    count = count + 1
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}`:
            text "Presenter"
        if e.name == "detail":
          column navigationKey=`${e.id}` navigationSelectedDetent=stop navigationDetentRequest=serial navigationGrabber=(count == 0 ? "visible" : "hidden") navigationBar="none" position="absolute" inset=0 testId="detail":
            text `Count ${count}`
            button "Grow" press=choose("large") testId="grow"
            button "Shrink" press=choose("300") testId="shrink"
            button "Clear" press=choose("") testId="clear"
            button "Other" press=choose("medium") testId="other"
            button "Bump" press=bump testId="bump"
"#;
    let page = source.replace(r#"modal detents="large 300""#, "").replace(
        "navigationSelectedDetent=stop",
        r#"navigationPresentation="modal" navigationDetent="300 large" navigationSelectedDetent=stop"#,
    );
    let both = page.replace(
        r#"detail "/detail""#,
        r#"detail "/detail" modal detents="large 300""#,
    );
    for (source, large, small) in [(source, 1, 2), (&both, 1, 2), (&page, 2, 1)] {
        check_selection(source, large, small);
    }
}

#[cfg(exact_native)]
fn check_selection(source: &str, large: u32, small: u32) {
    let plan = compile(source);
    let mut engine = grouped::uikit(&plan, host(sample_at(390., 810.).viewport()));
    engine.open("/detail").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let root = node_id(&mut engine, "detail");
    let mut grabber = 1;
    for (id, expected, request) in [
        ("", small, 0),
        ("grow", large, 1),
        ("bump", large, 1),
        ("grow", large, 2),
        ("other", 0, 0),
        ("shrink", small, 4),
        ("clear", 1, 5),
    ] {
        if !id.is_empty() {
            let node = node_id(&mut engine, id);
            assert_eq!(
                engine.post(exact_engine_api::Event::Press { node }),
                Verdict::Queued
            );
            assert_eq!(engine.run(), Verdict::Accepted);
            sync_snapshot(&mut engine, &mut scene);
        }
        let (chrome, _) = scene.row::<exact_scene::Chrome>(root).unwrap();
        assert_eq!(chrome.selected_detent, expected, "{id}");
        assert_eq!(chrome.detent_request, request, "{id}");
        if id == "bump" {
            grabber = 2;
        }
        assert_eq!(chrome.sheet_grabber, grabber, "{id}");
    }
}

#[cfg(all(exact_native, not(any(exact_host_appkit, exact_android_canvas))))]
#[test]
fn a_shared_page_leaves_the_routes_own_stops_intact() {
    let source = r#"routes nav:
  home "/":
    detail "/detail" modal detents="120 medium large"
    plain "/plain" modal
component App:
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}`:
            text "Presenter"
        else:
          column navigationKey=`${e.id}` navigationPresentation="modal" navigationDetent="200 large" testId="page":
            text "Definition"
"#;
    let restricted = source
        .replace("else:", r#"if e.name == "detail":"#)
        .replace("200 large", "large");
    for (page, expected) in [(source, 0), (restricted.as_str(), 0b100)] {
        let plan = compile(page);
        let mut engine = grouped::uikit(&plan, host(sample_at(390., 810.).viewport()));
        engine.open("/detail").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let root = node_id(&mut engine, "page");
        assert!(scene.entries().iter().any(|(entry, _)| entry.node == root));
        let (chrome, _) = scene.row::<exact_scene::Chrome>(root).unwrap();
        assert_eq!(chrome.sheet_stops, expected);
    }
}

#[cfg(all(exact_native, not(any(exact_host_appkit, exact_android_canvas))))]
#[test]
fn a_page_publishes_the_stops_it_leaves_available() {
    let source = r#"
routes nav:
  home "/":
    detail "/detail" modal detents="large 120 medium" undimmed="120"
component App:
  state stops = 0
  action choose(value: number):
    stops = value
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}`:
            text "Presenter"
        if e.name == "detail":
          column navigationKey=`${e.id}` navigationDetent=(stops == 0 ? "120 medium large" : (stops == 1 ? "medium large" : "120")) navigationBar="none" position="absolute" inset=0 testId="detail":
            button "All" press=choose(0) testId="all"
            button "Taller" press=choose(1) testId="taller"
            button "Peek" press=choose(2) testId="peek"
"#;
    let plan = compile(source);
    let mut engine = grouped::uikit(&plan, host(sample_at(390., 810.).viewport()));
    engine.open("/detail").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let root = node_id(&mut engine, "detail");
    let visit = |scene: &Snapshot| {
        let entries = scene.entries();
        entries
            .iter()
            .find(|(e, _)| e.node == root)
            .unwrap()
            .0
            .visit
    };
    let opened = visit(&scene);
    for (id, stops) in [("", 0), ("taller", 0b101), ("peek", 0b010), ("all", 0)] {
        if !id.is_empty() {
            let node = node_id(&mut engine, id);
            assert_eq!(
                engine.post(exact_engine_api::Event::Press { node }),
                Verdict::Queued
            );
            assert_eq!(engine.run(), Verdict::Accepted);
            sync_snapshot(&mut engine, &mut scene);
        }
        let (chrome, _) = scene.row::<exact_scene::Chrome>(root).unwrap();
        assert_eq!(
            (chrome.sheet_stops, chrome.selected_detent),
            (stops, 0),
            "{id}"
        );
        assert_eq!(visit(&scene), opened);
    }
}

#[cfg(exact_native)]
#[test]
fn search_over_selection_keeps_the_source_live_only_while_it_owns_the_results() {
    let source = SOURCE.replace(
        "            h2 \"Library\"",
        r#"            h2 "Library"
              if segment == "Map":
                input type="search" aria-label="Search" aria-controls="found" searchResultsPlacement="detail" testId="query"
            column id="found" testId="matches":
              button "Alps" press=selectActivities testId="match""#,
    );
    let plan = compile(&source);
    let wide = sample_at(951., 669.);
    let narrow = sample_at(466., 678.);
    let mut engine = CoreEngine::new(&plan, 1, host(wide.viewport())).unwrap();
    engine.open("/detail").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let editor = mounted(&mut engine, &scene, "query");
    let result = mounted(&mut engine, &scene, "match");
    let selected = node_id(&mut engine, "detail");
    let visit = scene
        .entries()
        .into_iter()
        .find(|(e, _)| e.node == selected)
        .unwrap()
        .0
        .visit;
    let accepts = |s: &Snapshot, id: ContentOwnerId| {
        s.accepts_target(&exact_scene::Target::new(
            s.header.revision,
            id.node,
            id.generation,
        ))
    };
    assert!(accepts(&scene, editor));
    assert!(accepts(&scene, result));
    let stale = ContentOwnerId {
        generation: editor.generation + 1,
        ..editor
    };
    assert_eq!(
        engine.set_search_selection(visit, stale, true),
        Verdict::Idle
    );
    assert_eq!(
        engine.set_search_selection(visit, result, true),
        Verdict::Idle
    );
    assert_eq!(
        engine.set_search_selection(u64::MAX, editor, true),
        Verdict::Idle
    );
    assert_eq!(engine.resize_with_sample(narrow), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert!(!accepts(&scene, editor));
    assert!(!scene.inert(selected));
    assert_eq!(engine.resize_with_sample(wide), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(
        engine.set_search_selection(visit, editor, true),
        Verdict::Idle
    );
    assert_eq!(engine.resize_with_sample(narrow), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert!(
        accepts(&scene, editor),
        "covered selection disabled the active search field"
    );
    assert!(accepts(&scene, result), "result stopped receiving taps");
    assert_eq!(engine.url(), "/detail");
    assert_eq!(
        engine.set_search_selection(visit, stale, false),
        Verdict::Idle
    );
    assert_eq!(engine.resize_with_sample(wide), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert!(!scene.inert(selected));
    assert!(accepts(&scene, editor));
    assert_eq!(
        engine.set_search_selection(visit, editor, true),
        Verdict::Idle
    );
    assert_eq!(engine.resize_with_sample(narrow), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert!(accepts(&scene, editor));
    assert!(scene.inert(selected));
    assert_eq!(
        engine.set_search_selection(visit, editor, false),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert!(!scene.inert(selected));
    assert!(!accepts(&scene, editor));
    assert!(!accepts(&scene, result));

    // A result can retire its field without dismissing the controller first.
    assert_eq!(engine.resize_with_sample(wide), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(
        engine.set_search_selection(visit, editor, true),
        Verdict::Idle
    );
    assert_eq!(engine.resize_with_sample(narrow), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert!(accepts(&scene, result));
    assert_eq!(
        engine.post(exact_engine_api::Event::Press { node: result.node }),
        Verdict::Queued
    );
    assert_eq!(engine.run(), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert!(!accepts(&scene, editor));
    assert!(
        !scene.inert(selected),
        "a retired field kept the selection covered"
    );
}

pub(super) fn press(engine: &mut CoreEngine, scene: &mut Snapshot, id: &str) {
    let node = node_id(engine, id);
    assert_eq!(
        engine.post(exact_engine_api::Event::Press { node }),
        Verdict::Queued
    );
    assert_eq!(engine.run(), Verdict::Accepted);
    sync_snapshot(engine, scene);
}

const SPLIT_READ: &str = r#"
routes nav:
  home "/" split Shortcuts width=320 empty=Inbox:
    item "/item" Detail
    cover "/cover" fullscreen Cover
component App:
  view:
    main width="100%" height="100%":
      outlet
component Shortcuts:
  derive collapsed = splitCollapsed(nav, "home")
  action present:
    nav = push(nav, "/cover")
  view:
    column position="absolute" inset=0 testId="master":
      text (collapsed ? "List" : "Shortcuts") testId="layout"
      button "Present" press=present testId="present"
component Inbox:
  view:
    column position="absolute" inset=0 testId="empty":
      text "Inbox"
component Detail:
  view:
    column position="absolute" inset=0 testId="selected":
      text "Message"
component Cover:
  action dismiss:
    nav = back(nav)
  view:
    button "Dismiss" press=dismiss testId="dismiss"
"#;

fn split_reader(plan: &Plan, sample: ViewportSample) -> CoreEngine {
    let inputs = host(sample.viewport());
    let links = exact_core_link::development(plan, inputs.column, false);
    CoreEngine::selected(plan, 1, inputs, links).unwrap()
}

fn check_split(engine: &mut CoreEngine, scene: &Snapshot, width: f32, collapsed: bool) {
    if collapsed {
        assert_eq!(node_text(engine, scene, "layout"), "List");
        assert_eq!(node_frame(engine, scene, "master").2, width);
    } else {
        assert_eq!(node_text(engine, scene, "layout"), "Shortcuts");
        assert_eq!(node_frame(engine, scene, "master").2, 320.);
        assert_eq!(node_frame(engine, scene, "empty").2, width - 320.);
    }
}

#[test]
fn split_collapsed_reads_the_first_projection_and_the_same_resize_turn() {
    let landscape = sample_at(667., 375.);
    let mut compact = landscape;
    compact.preferences = 1 << 30;
    for threshold in ["", " minWidth=600"] {
        let source = SPLIT_READ.replace("width=320", &format!("width=320{threshold}"));
        let plan = contract::bake(compile(&source), ()).unwrap();
        let mut engine = split_reader(&plan, landscape);
        assert_eq!(engine.resize_with_sample(compact), Verdict::Accepted);
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let automatic = threshold.is_empty();
        check_split(&mut engine, &scene, 667., automatic);
        assert_eq!(engine.resize_with_sample(landscape), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        check_split(&mut engine, &scene, 667., false);
        press(&mut engine, &mut scene, "present");
        press(&mut engine, &mut scene, "dismiss");
        check_split(&mut engine, &scene, 667., false);
        for (sample, collapsed) in [
            (compact, automatic),
            (landscape, false),
            (sample_at(599., 375.), true),
            (sample_at(600., 375.), false),
            (sample_at(599.999, 375.), false),
        ] {
            assert!(matches!(
                engine.resize_with_sample(sample),
                Verdict::Accepted | Verdict::Idle
            ));
            sync_snapshot(&mut engine, &mut scene);
            check_split(&mut engine, &scene, sample.width.round(), collapsed);
            assert!(engine.take_revision().unwrap().is_none());
        }
    }
}

#[test]
fn split_collapsed_and_both_pane_widths_survive_a_refused_resize() {
    // Twelve lines of large type overflow layout only in the collapsed branch.
    let source = SPLIT_READ
        .replace(
            "component App:",
            r#"component App:
  derive oneColumn = splitCollapsed(nav, "home")"#,
        )
        .replace(
            "      outlet",
            r#"      text (oneColumn ? "abcdefghijkl" : "x") font-size=3000000
      outlet"#,
        );
    let plan = compile(&source);
    let wide = sample_at(667., 375.);
    let mut engine = split_reader(&plan, wide);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let mut compact = wide;
    compact.preferences = 1 << 30;
    assert_eq!(engine.resize_with_sample(compact), Verdict::CommitRefused);
    assert!(engine.take_revision().unwrap().is_none());
    assert_eq!(
        engine.derive_by_name("oneColumn"),
        Some(&exact_plan::Value::Bool(false))
    );
    check_split(&mut engine, &scene, 667., false);
    // A width-only resize inherits the last committed trait in both readers.
    assert_eq!(
        engine.resize(sample_at(668., 375.).viewport()),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    check_split(&mut engine, &scene, 668., false);
}

#[test]
fn split_collapsed_distinguishes_nested_rows_and_a_hidden_sidebar() {
    let source = SPLIT_READ
        .replace(
            "item \"/item\" Detail",
            "item \"/item\" split Detail width=300 minWidth=1000:\n      leaf \"/item/leaf\" Inbox",
        )
        .replace(
            "text \"Message\"",
            r#"text `${splitCollapsed(nav, "home")} ${splitCollapsed(nav, "item")}` testId="both""#,
        );
    let plan = compile(&source);
    let mut engine = split_reader(&plan, sample_at(667., 670.));
    engine.open("/item/leaf").unwrap();
    let mut scene = Snapshot::default();
    for (sample, text, width) in [
        (sample_at(667., 670.), "false true", 347.),
        (sample_at(1000., 670.), "false false", 300.),
        (duo_poses().0, "false false", 456.),
        (sample_at(599., 670.), "true true", 599.),
    ] {
        engine.resize_with_sample(sample);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "both"), text);
        assert_eq!(node_frame(&mut engine, &scene, "selected").2, width);
    }
}

const HIDING: &str = r#"
routes nav:
  library "/" split Library width=320 minWidth=700 empty=Empty:
    article "/article" Article
component App:
  view:
    main width="100%" height="100%":
      outlet
component Library:
  action open:
    nav = push(nav, "/article")
  view:
    column position="absolute" inset=0 testId="library":
      button "Open" press=open testId="open"
      list virtualized=true height=400 estimated-item-height=50 testId="rows":
        for n in range(100) key=n:
          row height=50:
            text `${n}`
component Article:
  action reveal:
    showPane("library")
  action focus:
    hidePane("library")
  view:
    column position="absolute" inset=0 testId="article":
      text `${paneHidden(nav, "library")} ${splitCollapsed(nav, "library")}` testId="answers"
      button "Show" press=reveal testId="show"
      button "Hide" press=focus testId="hide"
      list virtualized=true height=400 estimated-item-height=50 testId="text":
        for n in range(100) key=n:
          row height=50:
            text `${n}`
component Empty:
  action offer:
    showPane("library")
  view:
    column position="absolute" inset=0 testId="empty":
      text `${paneHidden(nav, "library")} ${splitCollapsed(nav, "library")}` testId="library-is"
      button "Show the library" press=offer testId="offer"
"#;

/// Whoever hides the library, the article gets its place, and nothing else changes.
#[test]
fn a_hidden_pane_leaves_the_route_and_both_scroll_positions() {
    let plan = compile(HIDING);
    let wide = sample_at(1200., 800.);
    let mut engine = split_reader(&plan, wide);
    engine.open("/article").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    for (port, y) in [("rows", 700.), ("text", 900.)] {
        let node = node_id(&mut engine, port);
        let motion = exact_engine_api::ScrollMotion::Offset(y);
        engine.post(exact_engine_api::Event::Scroll {
            node,
            motion,
            position: None,
        });
        assert_eq!(engine.run(), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
    }
    let visits = |engine: &CoreEngine| engine.slot_by_name("nav").cloned();
    let before = visits(&engine);
    let check = |engine: &mut CoreEngine,
                 scene: &mut Snapshot,
                 answers: &str,
                 library: f32,
                 article: f32| {
        sync_snapshot(engine, scene);
        assert_eq!(node_text(engine, scene, "answers"), answers);
        assert_eq!(node_frame(engine, scene, "library").2, library);
        assert_eq!(node_frame(engine, scene, "article").2, article);
        let hidden = answers.starts_with("true");
        assert_eq!(engine.column_rects()[0].visible, !hidden || article == 600.);
        let page = node_id(engine, "library");
        assert_eq!(scene.inert(page), hidden || article == 600.);
        for (port, y) in [("rows", 700.), ("text", 900.)] {
            let node = node_id(engine, port);
            let position = engine.probe_window_position(node).unwrap();
            assert_eq!(position.offset, y, "{port} at {answers}");
        }
        assert_eq!(visits(engine), before);
    };
    check(&mut engine, &mut scene, "false false", 320., 880.);
    // The app, and then the system's own control for route 1.
    for app in [true, false] {
        if app {
            press(&mut engine, &mut scene, "hide");
        } else {
            assert_eq!(engine.set_split_width(1, 0), Verdict::Accepted);
        }
        check(&mut engine, &mut scene, "true false", 320., 1200.);
        if app {
            press(&mut engine, &mut scene, "show");
        } else {
            assert_eq!(engine.set_split_width(1, u32::MAX), Verdict::Accepted);
        }
        check(&mut engine, &mut scene, "false false", 320., 880.);
    }
    // The choice waits while the window has one column.
    press(&mut engine, &mut scene, "hide");
    check(&mut engine, &mut scene, "true false", 320., 1200.);
    engine.resize_with_sample(sample_at(600., 800.));
    check(&mut engine, &mut scene, "true true", 600., 600.);
    engine.resize_with_sample(wide);
    check(&mut engine, &mut scene, "true false", 320., 1200.);
    engine.resize_with_sample(sample_at(600., 800.));
    press(&mut engine, &mut scene, "show");
    check(&mut engine, &mut scene, "false true", 600., 600.);
    engine.resize_with_sample(wide);
    check(&mut engine, &mut scene, "false false", 320., 880.);
}

/// With nothing open, the placeholder tells that the library is hidden, and shows it again. It
/// keeps up with the window while a narrow one covers it.
#[test]
fn a_placeholder_reads_the_choice_and_the_room() {
    let plan = compile(HIDING);
    let mut engine = split_reader(&plan, sample_at(1200., 800.));
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let check = |engine: &mut CoreEngine, scene: &mut Snapshot, library: &str, width: f32| {
        sync_snapshot(engine, scene);
        assert_eq!(node_text(engine, scene, "library-is"), library);
        assert_eq!(node_frame(engine, scene, "empty").2, width);
    };
    check(&mut engine, &mut scene, "false false", 880.);
    assert_eq!(engine.set_split_width(1, 0), Verdict::Accepted);
    check(&mut engine, &mut scene, "true false", 1200.);
    engine.resize_with_sample(sample_at(600., 800.));
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "library-is"), "true true");
    engine.resize_with_sample(sample_at(1200., 800.));
    check(&mut engine, &mut scene, "true false", 1200.);
    press(&mut engine, &mut scene, "offer");
    check(&mut engine, &mut scene, "false false", 880.);
}

/// The page of a list and the person each hide it, and neither answers for the other. An app that
/// names one of its lists lets the person hide the others too.
#[test]
fn a_pane_is_in_view_while_neither_its_page_nor_the_person_hides_it() {
    let plan = compile(
        r#"
routes nav:
  tab library "/" split width=320 minWidth=700:
    article "/article"
  tab archive "/archive" split width=300 minWidth=700:
    item "/item"
component App:
  state closed = false
  action turn:
    closed = !closed
  action other:
    nav = select(nav, "archive")
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      button "Turn" press=turn testId="turn"
      button "Other" press=other testId="other"
      text (paneHidden(nav, "library") ? "hidden" : "shown") testId="answer"
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationSplit=(e.name != "library" ? "" : closed ? "collapsed" : "280") position="absolute" inset=0:
          text e.name
"#,
    );
    let mut engine = split_reader(&plan, sample_at(1200., 800.));
    engine.open("/article").unwrap();
    let mut scene = Snapshot::default();
    let mut check = |engine: &mut CoreEngine, answer: &str, columns: &[(u32, bool)]| {
        sync_snapshot(engine, &mut scene);
        let rects = engine.column_rects();
        let found: Vec<_> = rects.iter().map(|c| (c.width_px, c.visible)).collect();
        assert_eq!(found, columns);
        assert_eq!(node_text(engine, &scene, "answer"), answer);
    };
    check(&mut engine, "shown", &[(280, true), (920, true)]);
    assert_eq!(engine.set_split_width(1, 0), Verdict::Accepted);
    check(&mut engine, "hidden", &[(280, false), (1200, true)]);
    let press = |engine: &mut CoreEngine, name| {
        let node = node_id(engine, name);
        engine.post(exact_engine_api::Event::Press { node });
        assert_eq!(engine.run(), Verdict::Accepted);
    };
    press(&mut engine, "turn");
    check(&mut engine, "hidden", &[(1200, true)]);
    assert_eq!(engine.set_split_width(1, u32::MAX), Verdict::Accepted);
    check(&mut engine, "shown", &[(1200, true)]);
    press(&mut engine, "turn");
    check(&mut engine, "shown", &[(280, true), (920, true)]);

    press(&mut engine, "other");
    check(&mut engine, "shown", &[(300, true), (900, true)]);
    let archive = 1 + plan.route_splits[1].route.0;
    assert_eq!(engine.set_split_width(archive, 0), Verdict::Accepted);
    check(&mut engine, "shown", &[(300, false), (1200, true)]);
}
