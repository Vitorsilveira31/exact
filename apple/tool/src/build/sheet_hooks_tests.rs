//! How routed sheets are sized, chosen and hosted.
use super::*;

#[test]
fn only_fitted_sheets_with_scroll_ports_link_the_axis_reader() {
    let mut hooks = super::super::super::SwiftHooks {
        window_host: true,
        modal_sheets: true,
        viewport: true,
        scroll: true,
        route_detents: vec![(2, vec!["large".into()])],
        ..Default::default()
    };
    let mut output = String::new();
    hooks.emit(&mut output);
    assert!(!output.contains("func fittedAxis("));
    hooks.route_detents.push((3, vec!["fit-content".into()]));
    output.clear();
    hooks.emit(&mut output);
    let (_, axis) = output.split_once("func fittedAxis(").unwrap();
    let (body, _) = axis.split_once("\n}").unwrap();
    for term in [
        "[3] as [UInt32]",
        "entry.modal_group != 0",
        "entry.presentation == ScenePresentation.sheet",
        "chrome.scroll == id",
        "extent?.report_axis",
    ] {
        assert!(body.contains(term), "{body}");
    }
    assert!(!body.contains("zoomLimit"));
    hooks.scroll_zoom = true;
    output.clear();
    hooks.emit(&mut output);
    assert!(output.contains("zoomLimit(scene, id) == 0"));
    hooks.scroll = false;
    output.clear();
    hooks.emit(&mut output);
    assert!(!output.contains("func fittedAxis("));
}

#[test]
fn reusable_sheet_hosts_read_the_loaded_routes_in_declaration_and_height_order() {
    let plan = contract::compile(include_str!("../../../development/app.contract")).unwrap();
    for (resident, dynamic, navigation, canvas) in [
        (true, false, true, false),
        (false, true, true, false),
        (false, false, true, false),
        (false, true, false, false),
        (true, false, true, true),
    ] {
        let mut hooks = super::super::super::SwiftHooks {
            resident,
            canvas,
            scroll: true,
            viewport: true,
            ..Default::default()
        };
        hooks
            .owner
            .select_geometry(&plan, resident, dynamic, canvas);
        hooks.configure_window_hosts(&plan, navigation, false, false, true, dynamic);
        let mut output = String::new();
        hooks.emit(&mut output);
        for needle in [
            "exact_session_route_stops(",
            "exact_session_inset_readers(session)",
            "insets.controller",
            "insets.routed",
            "insets.regions",
            "insets.padding",
            "insets.dynamic_padding",
            "loadedRoutes(self)?.detents(",
            "exact_session_sheet_preferences(",
            "func configureRouteSheet(",
            "func updateFormSheetHeights(",
            "sheet.prefersEdgeAttachedInCompactHeight",
            "sheet.prefersScrollingExpandsWhenScrolledToEdge",
            "sheet.widthFollowsPreferredContentSizeWhenEdgeAttached",
            "sheet.largestUndimmedDetentIdentifier =",
            "func reportSheetInteraction(",
            "exact_session_set_sheet_interaction(",
            "requestedSheetStop(_ view: SessionView",
            "routeInitialDetent(_ view: SessionView",
            "applyRouteGrabber(view, root, sheet, initial: true)",
            "fittedRouteDetent(",
        ] {
            assert_eq!(
                output.contains(needle),
                navigation && !canvas && (resident || dynamic),
                "{needle}"
            );
        }
    }
}

#[test]
fn loaded_sheet_stops_preserve_the_declared_index_after_sorting() {
    use std::ffi::{c_char, c_void, CStr};
    type Stops = Vec<(u32, usize, String, f64)>;
    extern "C" fn add(
        context: *mut c_void,
        route: u32,
        index: usize,
        unit: *const c_char,
        height: f64,
    ) {
        // The callback borrows the vector for this call and the unit is a static C string.
        let stops = unsafe { &mut *context.cast::<Stops>() };
        let name = unsafe { CStr::from_ptr(unit) }
            .to_string_lossy()
            .into_owned();
        stops.push((route, index, name, height));
    }
    let plan = contract::compile(
        r#"
routes nav:
  home "/":
    form "/form" modal sizing="form" width=640 -exact-sheet-placement="trailing" detents="large,50%" undimmed="50%" edgeAttached=true scrollExpands=false widthFollowsPreferredContentSize=true:
      child "/form/child" modal sizing="page" detents="medium large" scrollExpands=true widthFollowsPreferredContentSize=false
    panel "/panel" modal detents="300 180" undimmed="300"
    fit "/fit" modal detents="fit-content"
    plain "/plain" modal
component App:
  view:
    column navigationKey="5" navigationPresentation="modal" navigationDetent="fit-content large":
      text "Home"
"#,
    )
    .unwrap();
    #[derive(Default)]
    struct Preferences {
        placements: Vec<(u32, i32)>,
        sizes: Vec<(u32, bool, f64)>,
        options: Vec<(u32, bool, Option<bool>, Option<bool>, usize)>,
    }
    extern "C" fn size(raw: *mut c_void, route: u32, form: bool, width: f64) {
        let rows = unsafe { &mut *raw.cast::<Preferences>() };
        rows.sizes.push((route, form, width));
    }
    extern "C" fn options(
        raw: *mut c_void,
        route: u32,
        edge: bool,
        expands: *const bool,
        follows: *const bool,
        limit: usize,
    ) {
        // All pointers are borrowed only for this synchronous callback.
        unsafe {
            (*raw.cast::<Preferences>()).options.push((
                route,
                edge,
                expands.as_ref().copied(),
                follows.as_ref().copied(),
                limit,
            ));
        }
    }
    extern "C" fn place(raw: *mut c_void, route: u32, placement: i32) {
        unsafe {
            (*raw.cast::<Preferences>())
                .placements
                .push((route, placement));
        }
    }
    let mut rows = Preferences::default();
    exact_apple_session::sheet_preferences(
        &plan,
        std::ptr::from_mut(&mut rows).cast(),
        size,
        options,
        place,
    );
    assert_eq!(rows.placements, [(2, 3)]);
    assert_eq!(rows.sizes, [(2, true, 640.), (3, false, 0.)]);
    assert_eq!(
        rows.options,
        [
            (2, true, Some(false), Some(true), 2),
            (3, false, Some(true), Some(false), 0),
            (4, false, None, None, 1),
        ]
    );
    let mut stops = Stops::new();
    exact_apple_session::route_stops(&plan, std::ptr::from_mut(&mut stops).cast(), add);
    assert_eq!(
        stops,
        [
            (2, 1, "pct".into(), 0.5),
            (2, 0, "large".into(), 0.),
            (3, 0, "medium".into(), 0.),
            (3, 1, "large".into(), 0.),
            (4, 1, "pt".into(), 180.),
            (4, 0, "pt".into(), 300.),
            (5, 0, "fit".into(), 0.),
        ]
    );
    stops.clear();
    exact_apple_session::page_stops(&plan, std::ptr::from_mut(&mut stops).cast(), add);
    let page = stops[0].0;
    assert_eq!(
        stops,
        [(page, 0, "fit".into(), 0.), (page, 1, "large".into(), 0.)]
    );
}

#[test]
fn declared_route_detents_emit_links_swift_table_and_omit_when_unused() {
    let src = r#"
routes nav
  home "/" Home
    sheet "/sheet" modal Sheet detents="medium,large"
    custom "/custom" modal Custom detents="240 60% fit-content large"
    huge "/huge" modal Huge detents="1e70"
component App
  view
    column
      outlet
component Home
  view
    text "Home"
component Sheet
  view
    text "Sheet"
component Custom
  view
    text "Custom"
component Huge
  view
    text "Huge"
"#;
    let plan = contract::compile(src).unwrap();
    assert!(owner_policy(&plan).enabled);
    let fixed = contract::compile(&src.replace("fit-content ", "")).unwrap();
    assert!(!owner_policy(&fixed).enabled);
    let specs = route_detent_specs(&plan);
    assert_eq!(specs.len(), 3);
    assert_eq!(specs[0], (2, vec!["medium".into(), "large".into()]));
    assert_eq!(specs[1].0, 3);
    assert_eq!(specs[1].1, ["240", "60%", "fit-content", "large"]);
    assert_eq!(specs[2], (4, vec!["1e70".into()]));
    let session_hooks = |route_detents| {
        let hooks = super::super::super::SwiftHooks {
            window_host: true,
            route_detents,
            ..Default::default()
        };
        let mut out = String::new();
        emit_session_hooks(&mut out, &hooks);
        out
    };
    let out = session_hooks(specs);
    assert!(
        out.contains("case 2: return [.medium(), .large()]"),
        "{out}"
    );
    assert!(
        out.contains("exact.route.3.pt.0")
            && out.contains("CGFloat(2.4e2)")
            && out.contains("exact.route.3.pct.1")
            && out.contains("exact.route.3.fit.2")
            && out.contains("fittedRouteDetent(self, visit, ")
            && out.contains(".large()")
            && out.contains("CGFloat(1e70)"),
        "{out}"
    );
    // Zero-cost inline stub when no route declares valid detents (P9).
    for empty_specs in [vec![], vec![(9, vec!["bogus".into()])]] {
        let plain = session_hooks(empty_specs);
        assert!(
            plain.contains("@inline(__always) func declaredRouteDetents"),
            "{plain}"
        );
    }

    // Provably comparable detent lists sort into ascending UIKit order while preserving the first
    // declared detent via routeInitialDetent; incomparable cross-kind pairs keep relative order
    // while still placing large last (P9/P18).
    let descending = vec![
        (1, vec!["large".into(), "medium".into()]),
        (2, vec!["80%".into(), "40%".into()]),
        (3, vec!["500".into(), "240".into()]),
        (4, vec!["large".into(), "fit-content".into()]),
        (5, vec!["large".into(), "medium".into(), "240".into()]),
        (6, vec!["240".into(), "large".into(), "medium".into()]),
        (7, vec!["medium".into(), "large".into()]),
        (8, vec!["medium".into(), "600".into()]),
        (9, vec!["20%".into(), "500".into()]),
        (10, vec!["240".into(), "fit-content".into()]),
    ];
    let sorted_out = session_hooks(descending.clone());
    assert!(
        sorted_out.contains("case 1: return [.medium(), .large()]"),
        "{sorted_out}"
    );
    let pct_line = sorted_out
        .lines()
        .find(|l| l.contains("case 2:"))
        .expect("route 2 detents");
    assert!(
        pct_line.find("exact.route.2.pct.1").unwrap()
            < pct_line.find("exact.route.2.pct.0").unwrap(),
        "{pct_line}"
    );
    let pt_line = sorted_out
        .lines()
        .find(|l| l.contains("case 3:"))
        .expect("route 3 detents");
    assert!(
        pt_line.find("exact.route.3.pt.1").unwrap() < pt_line.find("exact.route.3.pt.0").unwrap(),
        "{pt_line}"
    );
    let fit_line = sorted_out
        .lines()
        .find(|l| l.contains("case 4:"))
        .expect("route 4 detents");
    assert!(
        fit_line.find("exact.route.4.fit.1").unwrap() < fit_line.find(".large()").unwrap(),
        "{fit_line}"
    );
    let tri_line = sorted_out
        .lines()
        .find(|l| l.contains("case 5:"))
        .expect("route 5 detents");
    assert!(
        tri_line.find(".medium()").unwrap() < tri_line.find("exact.route.5.pt.2").unwrap()
            && tri_line.find("exact.route.5.pt.2").unwrap() < tri_line.find(".large()").unwrap(),
        "{tri_line}"
    );
    let med_pt = sorted_out
        .lines()
        .find(|l| l.contains("case 8:"))
        .expect("route 8 detents");
    assert!(
        med_pt.find(".medium()").unwrap() < med_pt.find("exact.route.8.pt.1").unwrap(),
        "incomparable medium,600 must keep authored order: {med_pt}"
    );
    let pct_pt = sorted_out
        .lines()
        .find(|l| l.contains("case 9:"))
        .expect("route 9 detents");
    assert!(
        pct_pt.find("exact.route.9.pct.0").unwrap() < pct_pt.find("exact.route.9.pt.1").unwrap(),
        "incomparable 20%,500 must keep authored order: {pct_pt}"
    );
    let pt_fit = sorted_out
        .lines()
        .find(|l| l.contains("case 10:"))
        .expect("route 10 detents");
    assert!(
        pt_fit.find("exact.route.10.pt.0").unwrap() < pt_fit.find("exact.route.10.fit.1").unwrap(),
        "incomparable 240,fit-content must keep authored order: {pt_fit}"
    );

    let mut init_out = String::new();
    emit_initial_detent_hook(&mut init_out, true, &descending);
    assert!(
        init_out.contains("case 1: return .large")
            && init_out.contains("case 2: return .init(\"exact.route.2.pct.0\")")
            && init_out.contains("case 3: return .init(\"exact.route.3.pt.0\")")
            && init_out.contains("case 4: return .large")
            && init_out.contains("case 5: return .large"),
        "{init_out}"
    );
    // Routes whose first declared detent stayed at index 0 omit initial selection overrides.
    for untouched in ["case 6:", "case 7:", "case 8:", "case 9:", "case 10:"] {
        assert!(!init_out.contains(untouched), "{untouched} in {init_out}");
    }

    // P9: when all routes are already ascending, emit_initial_detent_hook emits nothing.
    let mut ascending_only = String::new();
    emit_initial_detent_hook(
        &mut ascending_only,
        true,
        &[(7, vec!["medium".into(), "large".into()])],
    );
    assert!(ascending_only.is_empty(), "{ascending_only}");

    // End-to-end SwiftHooks::configure_window_hosts + emit wires both sorted detents and
    // routeInitialDetent (including `100%,240` preserving its custom percentage identifier).
    let desc_src = r#"
routes nav
  home "/" Home
    full "/full" modal Full detents="large,medium"
    pct "/pct" modal Pct detents="100%,240"
component App
  view
    column
      outlet
component Home
  view
    text "Home"
component Full
  view
    text "Full"
component Pct
  view
    text "Pct"
"#;
    let desc_plan = contract::compile(desc_src).unwrap();
    let navigation = false;
    let mut no_nav = super::super::super::SwiftHooks::default();
    no_nav.configure_window_hosts(&desc_plan, navigation, false, false, false, false);
    let mut omitted = String::new();
    no_nav.emit(&mut omitted);
    assert!(
        !omitted.contains("exact.route.3.pt.1") && !omitted.contains("func routeInitialDetent("),
        "builds without navigation must omit detent hooks:\n{omitted}"
    );
    let navigation = true;
    let mut hooks = super::super::super::SwiftHooks::default();
    hooks.configure_window_hosts(&desc_plan, navigation, false, false, false, false);
    let mut emitted = String::new();
    hooks.emit(&mut emitted);
    assert!(
        emitted.contains("case 2: return [.medium(), .large()]")
            && emitted.contains("case 2: return .large")
            && emitted
                .contains("case 3: return [.custom(identifier: .init(\"exact.route.3.pt.1\"))")
            && emitted.contains("case 3: return .init(\"exact.route.3.pct.0\")"),
        "full SwiftHooks emit must wire both sorted detents and routeInitialDetent:\n{emitted}"
    );
}

#[test]
fn routed_sheet_sizing_selects_only_the_declared_presentations() {
    let source = r#"
routes nav:
  home "/":
    edit "/edit" modal sizing="form" detents="large"
    detail "/detail" modal sizing="page"
    other "/other" modal
component App:
  view:
    main:
      text "Home"
"#;
    let render = |source: &str, navigation| {
        let plan = contract::compile(source).unwrap();
        let decoded = exact_plan::Plan::decode(&plan.encode()).unwrap();
        let mut hooks = super::super::super::SwiftHooks::default();
        hooks.configure_window_hosts(&decoded, navigation, false, false, false, false);
        let mut emitted = String::new();
        hooks.emit(&mut emitted);
        emitted
    };
    let emitted = render(source, true);
    assert!(emitted.contains("case 2: nav.modalPresentationStyle = .formSheet"));
    assert!(emitted.contains("case 3: nav.modalPresentationStyle = .pageSheet"));
    assert!(!emitted.contains("nav.preferredContentSize"));
    assert!(!emitted.contains("func updateFormSheetHeights("));
    let sized = render(
        &source.replace(r#"sizing="form""#, r#"sizing="form" width=640.5"#),
        true,
    );
    assert!(sized.contains("func updateFormSheetHeights("));
    assert!(sized
        .contains("nav.preferredContentSize = CGSize(width: 640.5, height: view.bounds.height)"));
    assert!(emitted.contains("case 2: return [.large()]"));
    assert!(!render(source, false).contains("func configureRouteSheet("));
    let automatic = source
        .replace(r#" sizing="form""#, "")
        .replace(r#" sizing="page""#, "");
    assert!(!render(&automatic, true).contains("func configureRouteSheet("));
    for invalid in [
        source.replace("form", "large"),
        source.replace("modal sizing", "fullscreen sizing"),
        source.replace("modal sizing", "sizing"),
        source.replace(r#""form""#, "true"),
    ] {
        assert_eq!(contract::compile(&invalid).unwrap_err().id, "route-sizing");
    }
}

#[test]
fn routed_sheet_interaction_uses_the_declared_identifier_after_sorting() {
    let source = r#"
routes nav:
  home "/":
    edit "/edit" modal detents="large 300" undimmed="300" edgeAttached=true
    other "/other" modal detents="medium,large" edgeAttached=true
component App:
  view:
    main:
      text "Home"
"#;
    let render = |source: &str, navigation| {
        let plan = contract::compile(source).unwrap();
        let decoded = exact_plan::Plan::decode(&plan.encode()).unwrap();
        let mut hooks = super::super::super::SwiftHooks::default();
        hooks.configure_window_hosts(&decoded, navigation, false, false, false, false);
        let mut emitted = String::new();
        hooks.emit(&mut emitted);
        emitted
    };
    let emitted = render(source, true);
    assert!(
        emitted.contains(r#"sheet.largestUndimmedDetentIdentifier = .init("exact.route.2.pt.1")"#)
    );
    assert_eq!(
        emitted
            .matches("sheet.prefersEdgeAttachedInCompactHeight = true")
            .count(),
        2
    );
    assert_eq!(
        emitted
            .matches("sheet.largestUndimmedDetentIdentifier =")
            .count(),
        1
    );
    assert!(emitted.contains("case 2: return .large"));
    assert!(!render(source, false).contains("func routeSheetOptions("));
    let plain = source
        .replace(r#" undimmed="300""#, "")
        .replace(" edgeAttached=true", "");
    assert!(!render(&plain, true).contains("func routeSheetOptions("));
    assert!(!emitted.contains("prefersScrollingExpandsWhenScrolledToEdge"));
    assert!(!emitted.contains("widthFollowsPreferredContentSizeWhenEdgeAttached"));

    let scroll = plain.replace("modal detents", "modal scrollExpands=false detents");
    let first = render(&scroll, true);
    assert_eq!(
        first
            .matches("sheet.prefersScrollingExpandsWhenScrolledToEdge = false")
            .count(),
        2
    );
    assert!(!first.contains("func reportSheetInteraction("));
    assert!(!first.contains("widthFollowsPreferredContentSizeWhenEdgeAttached"));
    assert!(!render(&scroll, false).contains("func routeSheetOptions("));

    let attached = source.replace(
        "edgeAttached=true",
        "edgeAttached=true widthFollowsPreferredContentSize=true scrollExpands=true",
    );
    let enabled = render(&attached, true);
    assert_eq!(
        enabled
            .matches("sheet.widthFollowsPreferredContentSizeWhenEdgeAttached = true")
            .count(),
        2
    );
    assert_eq!(
        enabled
            .matches("sheet.prefersScrollingExpandsWhenScrolledToEdge = true")
            .count(),
        2
    );
    let disabled = render(
        &attached.replace("ContentSize=true", "ContentSize=false"),
        true,
    );
    assert!(disabled.contains("sheet.widthFollowsPreferredContentSizeWhenEdgeAttached = false"));
    for invalid in [
        scroll.replace("scrollExpands=false", r#"scrollExpands="false""#),
        attached.replace(
            "widthFollowsPreferredContentSize=true",
            "widthFollowsPreferredContentSize=1",
        ),
        scroll
            .replace(
                "modal scrollExpands=false",
                "fullscreen scrollExpands=false",
            )
            .replace(r#" detents="large 300""#, "")
            .replace(r#" detents="medium,large""#, ""),
        source.replace("large 300", "large"),
        source.replace("large 300", "300,300"),
        source.replace(r#"undimmed="300""#, "undimmed=300"),
        source.replace("edgeAttached=true", r#"edgeAttached="true""#),
        source.replace(r#"modal detents="large 300""#, "fullscreen"),
    ] {
        assert_eq!(
            contract::compile(&invalid).unwrap_err().id,
            "route-sheet-options"
        );
    }
}

#[test]
fn routed_sheet_selection_tracks_declaration_order_only_for_selected_products() {
    let source = r#"
routes nav:
  home "/":
    detail "/detail" modal detents="large,300"
component App:
  state stop = "300"
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationSelectedDetent=stop:
          text "Content"
"#;
    let render = |source: &str, navigation| {
        let plan = contract::compile(source).unwrap();
        let mut hooks = super::super::super::SwiftHooks::default();
        hooks.configure_window_hosts(&plan, navigation, false, false, false, false);
        let mut emitted = String::new();
        hooks.emit(&mut emitted);
        emitted
    };
    let output = render(source, true);
    assert!(!output.contains("preferredPlacement"));
    let placed = render(
        &source.replace(
            "modal detents",
            r#"modal -exact-sheet-placement="trailing" detents"#,
        ),
        true,
    );
    assert!(placed.contains("case 2: sheet.preferredPlacement = .trailing"));
    assert!(!output.contains("reportSelectedStop"));
    let listener = source
        .replace(
            "  view:",
            "  action recordStop(word: string):\n    stop = word\n  view:",
        )
        .replace(
            "navigationSelectedDetent=stop",
            "-exact-detent-change=recordStop",
        );
    let observed = render(&listener, true);
    assert!(observed.contains("sheetStopIds(view, root)?.firstIndex(of: id)"));
    let controlled = render(
        &listener.replace(
            "-exact-detent-change",
            "navigationSelectedDetent=stop -exact-detent-change",
        ),
        true,
    );
    assert!(controlled.contains("let ids = sheetStopIds(view, root)"));
    assert!(!controlled.contains("row.sheet_stops"));
    assert!(observed.contains("old.index == index"));
    assert!(observed.contains("!snapshot.inert(root.node)"));
    assert!(observed.contains("node.flags & SceneFlag.disabled == 0"));
    assert!(observed.contains(".detentchange, request: root.visit"));
    assert!(!output.contains("applyRouteGrabber"));
    let only_grabber = source.replace(
        "navigationSelectedDetent=stop",
        r#"navigationGrabber="visible""#,
    );
    let grabber = render(&only_grabber, true);
    assert!(grabber.contains("applyRouteGrabber(view, root, sheet, initial: true)"));
    assert!(grabber.contains("if change.grabber"));
    let both = render(
        &only_grabber.replace(
            "navigationGrabber=",
            "navigationSelectedDetent=stop navigationGrabber=",
        ),
        true,
    );
    assert!(both.contains("if change.stop, let id = requestedSheetStop("));
    assert!(!grabber.contains("sheet.selectedDetentIdentifier ="));
    assert!(!render(&only_grabber, false).contains("applyRouteGrabber"));
    let dialog = source
        .replace(" navigationSelectedDetent=stop", "")
        .replace(
            r#"text "Content""#,
            r#"dialog id="menu" navigationGrabber="hidden":
            text "Menu""#,
        );
    assert!(!render(&dialog, true).contains("applyRouteGrabber"));
    assert!(output.contains("func requestedSheetStop("));
    assert!(output.contains("old.detent_request != row.detent_request"));
    assert_eq!(
        contract::compile(
            &source.replace("navigationSelectedDetent=stop", "navigationDetentRequest=1")
        )
        .unwrap_err()
        .id,
        "lower-attr-value"
    );
    assert!(output.contains(r#"case 2: ids = [.large, .init("exact.route.2.pt.1")]"#));
    assert!(output.contains("sheet.animateChanges"));
    assert!(!render(source, false).contains("func requestedSheetStop("));
    assert!(
        !render(&source.replace(" navigationSelectedDetent=stop", ""), true)
            .contains("func requestedSheetStop(")
    );
    assert_eq!(
        contract::compile(&source.replace("column navigationKey=`${e.id}`", "column"))
            .unwrap_err()
            .id,
        "lower-attr-value"
    );
}

#[test]
fn only_a_page_that_limits_its_stops_links_their_change() {
    let source = r#"
routes nav:
  home "/":
    detail "/detail" modal detents="large 120" undimmed="120"
component App:
  state stop = ""
  state editing = false
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back":
      for e in stack(nav) key=e.id:
        if e.name == "detail":
          column navigationKey=`${e.id}` navigationSelectedDetent=stop navigationDetent=(editing ? "large" : "120 large"):
            text "Content"
        else:
          text "Home"
"#;
    let render = |source: &str| {
        let plan = contract::compile(source).unwrap();
        let mut hooks = super::super::super::SwiftHooks::default();
        hooks.configure_window_hosts(&plan, true, false, false, false, false);
        let mut emitted = String::new();
        hooks.emit(&mut emitted);
        (hooks.sheet_stops, emitted)
    };
    let (limits, swift) = render(source);
    assert!(limits);
    // The page owns one table of identifiers, the change and the report without a limit.
    for part in [
        r#"case 2: ids = [.large, .init("exact.route.2.pt.1")]"#,
        "let ids = sheetStopIds(view, root) else",
        "sheet.largestUndimmedDetentIdentifier.flatMap(stops.firstIndex(of:))",
        "\n  limitSheetStops(view, root, sheet)\n}",
        "if change.offered {",
        "func limitSheetStops(",
    ] {
        assert_eq!(swift.matches(part).count(), 1, "{part}");
    }
    let listening = source
        .replace(
            "  view:",
            "  action report(word: string):\n    stop = word\n  view:",
        )
        .replace(
            "navigationSelectedDetent=stop",
            "navigationSelectedDetent=stop -exact-detent-change=report",
        );
    let (_, swift) = render(&listening);
    assert_eq!(swift.matches("func sheetStopIds(").count(), 1);
    assert!(swift.contains("sheetStopIds(view, root)?.firstIndex(of: id)"));
    assert!(swift.contains("if change.offered {"));
    let plain = source.replace(r#" navigationDetent=(editing ? "large" : "120 large")"#, "");
    let (limits, swift) = render(&plain);
    assert!(!limits);
    for part in ["sheetStopIds", "limitSheetStops", "offered", "sheet_stops"] {
        assert!(!swift.contains(part), "{part}");
    }
    // An installed app without that code refuses an update that needs it.
    let settings =
        |source: &str| super::super::numbered_settings(&contract::compile(source).unwrap());
    assert_eq!(settings(source).replace("limits\n", ""), settings(&plain));
    assert_ne!(settings(source), settings(&plain));
    // Without a request or an undimmed limit the page still links the change.
    let bare = source
        .replace(" navigationSelectedDetent=stop", "")
        .replace(r#" undimmed="120""#, "");
    let (_, swift) = render(&bare);
    assert!(swift.contains("func routeSheetOptions(") && swift.contains("if change.offered {"));
    assert!(!swift.contains("requestedSheetStop("));
    let other = bare.replace(
        "component App:",
        "    notes \"/notes\" modal detents=\"medium large\" undimmed=\"medium\"\ncomponent App:",
    );
    let (_, swift) = render(&other);
    assert!(swift.contains("func reportSheetInteraction("));
    assert!(!swift.contains("requestedSheetStop("));
}

#[test]
fn a_page_supplies_stops_only_when_the_route_leaves_them_open() {
    let plan = contract::compile(r#"routes nav:
  home "/":
    edit "/edit"
    share "/share" modal detents="large 300"
component App:
  view:
    main navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationPresentation="modal" navigationDetent="fit-content large" navigationSelectedDetent="large" navigationGrabber="visible" position="absolute" inset=0:
          text e.name
"#).unwrap();
    let mut hooks = super::super::super::SwiftHooks::default();
    hooks.configure_window_hosts(&plan, true, false, false, false, false);
    assert_eq!(hooks.route_detents.len(), 1);
    assert!(hooks.route_grabber && hooks.selected_stop);
    let [(page, words)] = hooks.page_detents.as_slice() else {
        panic!("missing page stops")
    };
    assert_eq!(words, &["fit-content", "large"]);
    let mut out = String::new();
    hooks.emit(&mut out);
    assert!(out.contains("switch page.site"));
    assert!(out.contains(&format!(
        "case {page}: return [fittedRouteDetent(self, visit,"
    )));
    assert!(out.contains(&format!(
        r#"case {page}: ids = [.init("exact.page.{page}.fit.0"), .large]"#
    )));
    assert!(out.contains(r#"case 3: ids = [.large, .init("exact.route.3.pt.1")]"#));
    assert!(owner_policy(&plan).reports_owners());
}
