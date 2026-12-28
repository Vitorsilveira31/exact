use super::SwiftHooks;

#[test]
fn timelines_without_keyframes_still_select_native_admission() {
    let source = r#"component App:
  view:
    scroll height=100 scroll-timeline="--swipe x":
      text "Food" animation-timeline="--swipe" animation-range="0px 16px"
"#;
    let plain = r#"component App:
  view:
    scroll height=100:
      text "Food"
"#;
    for (app, native) in [(source, true), (plain, false)] {
        let plan = contract::compile(app).unwrap();
        crate::admit::admit_ios_plan(&plan, &crate::root(), false).unwrap();
        assert!(!exact_core_link::plan_uses_animations(&plan));
        assert_eq!(crate::selection::native_hints(&plan), native);
    }
}

#[test]
fn only_a_view_timeline_links_the_subject_geometry() {
    use crate::build::{core_product::Selected, swift_link::select_opt_in_hosts, BuildAction};
    for (timeline, scroll, view) in [
        (r#""auto""#, false, false),
        (r#""--feed""#, true, false),
        (r#""view()""#, true, true),
        (r#"(on ? "auto" : "view(x)")"#, true, true),
    ] {
        let plan = contract::compile(&format!(
            r#"keyframes fade:
  from opacity=0.6
  to opacity=1
component App:
  state on = true
  view:
    scroll height=240 scroll-timeline="--feed y":
      text "Example" animation="fade 1s linear both" animation-timeline={timeline}
"#
        ))
        .unwrap();
        let mut sources = Vec::new();
        select_opt_in_hosts(
            &plan,
            &crate::root().join("apps/hello"),
            false,
            false,
            false,
            &mut sources,
            &Selected::of(&BuildAction::Link),
        )
        .unwrap();
        assert!(!crate::selection::reports(&plan));
        for (file, expected) in [
            ("ScrollTimelines.swift", scroll),
            ("ViewTimeline.swift", view),
        ] {
            assert_eq!(
                sources.iter().any(|p| p.ends_with(file)),
                expected,
                "{timeline} {file}"
            );
        }
    }
}

#[test]
fn a_drag_timeline_needs_a_drag_and_a_range_in_points() {
    let source = r#"keyframes fade:
  from opacity=0
  to opacity=1
component App:
  view:
    box gesture="swipe(right)" -exact-drag-timeline="--grade x":
      text "Good" animation="fade 1s linear both" animation-timeline="--grade" animation-range="0px 64px"
"#;
    let refused = |source: &str| {
        let plan = contract::compile(source).unwrap();
        crate::admit::admit_ios_plan(&plan, &crate::root(), false)
            .err()
            .map(|refusals| format!("{refusals:?}"))
            .unwrap_or_default()
    };
    let without = |text: &str, with: &str| {
        assert!(source.contains(text));
        refused(&source.replace(text, with))
    };
    let handles = include_str!("../../tests/gestures/gesture-timing/app.contract");
    assert_eq!(refused(handles), "");
    let unrelated = handles.replace(r#"id="image""#, r#"id="other""#);
    assert!(refused(&unrelated).contains("would stand still"));
    assert_eq!(refused(source), "");
    assert_eq!(without("0px 64px", "0px -64px"), "");
    assert_eq!(
        without(
            r#"gesture="swipe(right)" -exact-drag-timeline="--grade x""#,
            r#"-exact-drag-timeline="none""#
        ),
        ""
    );
    for (text, with) in [
        (r#" gesture="swipe(right)""#, ""),
        ("box gesture", r#"box scroll-timeline="--page" gesture"#),
        ("box gesture", r#"box transformDragFor="photo" gesture"#),
        ("swipe(right)", "tap(taps=2)"),
        ("swipe(right)", "long-press(duration=0.4)"),
        (
            "swipe(right)",
            "height-drag(min=100, max=300, detents=100 300)",
        ),
        ("--grade x", "--grade"),
        (
            r#"gesture="swipe(right)""#,
            r#"data-card=(1 + 1) gesture="tap(taps=2)""#,
        ),
    ] {
        let error = without(text, with);
        assert!(error.contains("would stand still"), "{with}: {error}");
    }
    for range in [
        "",
        r#" animation-range="0px""#,
        r#" animation-range="0% 50%""#,
    ] {
        let error = without(r#" animation-range="0px 64px""#, range);
        assert!(error.contains("two lengths"), "{range}: {error}");
    }
    for (gesture, axis) in [
        ("detents(translate, 0, 200)", "y"),
        ("photo-transform()", "x"),
        ("tap(taps=2); swipe(right)", "x"),
    ] {
        let moved = source.replace("swipe(right)", gesture);
        let moved = moved.replace("--grade x", &format!("--grade {axis}"));
        assert_eq!(refused(&moved), "", "{gesture}");
    }
    let own = without(
        " -exact-drag",
        r#" animation="fade 1s linear both" animation-timeline="--grade" animation-range="0px 64px" -exact-drag"#,
    );
    assert!(own.contains("on its own drag"), "{own}");
    // A scroller elsewhere takes the same name.
    let shared = source.replace(
        "  view:\n",
        "  view:\n   column:\n    scroll height=100 scroll-timeline=\"--grade y\":\n      text \"Row\"\n",
    );
    let shared_error = refused(&shared);
    assert!(shared_error.contains("the same name"), "{shared_error}");
    assert!(refused(&shared.replace("0px 64px", "0% 50%")).contains("two lengths"));
}

#[test]
fn scroll_drag_listeners_select_the_delegate_and_shown_input() {
    let source = r#"component App:
  state moving = false
  action grab:
    moving = true
  view:
    scroll height=120 scrolldragstart=grab:
      text (moving ? "Moving" : "Today")
"#;
    for (binding, listens, releases) in [
        ("scrolldragstart=grab", true, false),
        ("scrolldragend=grab", true, true),
        ("", false, false),
    ] {
        let plan = contract::compile(&source.replace("scrolldragstart=grab", binding)).unwrap();
        crate::admit::admit_ios_plan(&plan, &crate::root(), false).unwrap();
        let reports = crate::selection::reports(&plan);
        let native_hints = crate::selection::native_hints(&plan);
        assert_eq!(reports, listens);
        assert_eq!(native_hints, listens);
        let inputs = crate::build::CapturedInputs::for_plan(&plan, false, true, false, false);
        assert_eq!(inputs.unwrap().shown, listens);
        let mut sources = Vec::new();
        crate::build::captured_inputs::add_event_sources(&mut sources, &plan, false, false, false);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("NativeInput.swift")),
            listens
        );
        for (canvas, origin) in [(true, false), (false, true)] {
            let refusal = crate::build::sharing::command_refusal(&plan, canvas, origin);
            assert_eq!(refusal.is_some(), listens);
        }
        let mut links = String::new();
        SwiftHooks {
            scroll: true,
            native_hints,
            row_recycle: reports,
            owner: crate::build::swift_hooks::owner_policy(&plan),
            ..Default::default()
        }
        .emit(&mut links);
        assert_eq!(links.contains(".scrolldragstart"), listens);
        assert_eq!(links.contains(".scrolldragend"), releases);
        assert_eq!(links.contains("func scrollViewWillEndDragging("), releases);
        assert!(!links.contains("typealias PlatformScroll = CompletionScroll"));
        exact_core_link::emit_appkit(&plan, false, false, true, true).unwrap();
    }
    let column = contract::compile(&source.replace("scroll height", "column height")).unwrap();
    let refusals = crate::admit::admit_ios_plan(&column, &crate::root(), false).unwrap_err();
    assert!(refusals
        .iter()
        .any(|r| r.message.contains("handlers.scrolldragstart-target")));
}

#[test]
fn scroll_edge_hooks_are_emitted_only_when_selected() {
    let mut plain = String::new();
    SwiftHooks::default().emit(&mut plain);
    assert!(!plain.contains("scrollEdgeFaceHook"));
    assert!(!plain.contains("ScrollEdge"));
    assert!(!plain.contains("restoreBarEdge"));

    let mut wired = String::new();
    SwiftHooks {
        appearance: true,
        scroll_edge: true,
        ..SwiftHooks::default()
    }
    .emit(&mut wired);
    assert!(wired.contains("func restoreBarEdge"));
    assert!(wired.contains("func scrollGroundHook"));
    assert!(wired.contains(crate::build::SCROLL_EDGE_HOOKS));
}

#[test]
fn refresh_hooks_are_opt_in_and_ios_admission_accepts_refresh_on_scroll_and_list() {
    let mut plain = String::new();
    SwiftHooks::default().emit(&mut plain);
    for forbidden in [
        "RefreshHost",
        "syncRefresh",
        "flushPendingBeginRefreshing",
        "beginRefreshPostedTurn",
        "reconcileRefresh",
        "retireRefresh",
        "resetRecycledRefresh",
        "detachRefreshHost",
        "refreshFaceHook",
    ] {
        assert!(
            !plain.contains(forbidden),
            "default SwiftHooks must not emit refresh hook `{forbidden}`"
        );
    }

    let mut wired = String::new();
    SwiftHooks {
        refresh: true,
        row_recycle: true,
        ..SwiftHooks::default()
    }
    .emit(&mut wired);
    assert!(
        wired.contains("func closeRefreshHost(_ view: SessionView) { view.detachRefreshHost() }")
    );
    assert!(wired.contains(
        "func refreshFaceHook(_ view: SessionView, _ id: UInt32) { view.syncRefresh(id) }"
    ));
    assert!(wired.contains("func flushPendingBeginRefreshingHook(_ view: SessionView) { view.flushPendingBeginRefreshing() }"));
    assert!(wired.contains("func beginRefreshPostedTurnHook(_ view: SessionView) -> UInt64 { view.beginRefreshPostedTurn() }"));
    assert!(wired.contains("func reconcileRefreshHost(_ view: SessionView, _ turn: UInt64) { view.reconcileRefresh(completedTurn: turn) }"));
    assert!(wired.contains("func retireRefreshHook(_ view: SessionView, _ id: UInt32, _ child: UIView, _ keepingDisplay: Bool) { view.retireRefresh(id, child, keepingDisplay: keepingDisplay) }"));
    assert!(wired.contains("func resetRecycledRefreshHook(_ view: SessionView, _ id: UInt32, _ child: UIView) { view.resetRecycledRefresh(id, child) }"));

    let repo_root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .parent()
        .unwrap();
    let hello = contract::compile_path(&repo_root.join("apps/hello/app.contract")).unwrap();
    let hello = exact_plan::Plan::decode(&hello.encode()).unwrap();
    assert!(!exact_core_link::plan_uses_refresh(&hello));
    assert!(crate::build::CapturedInputs::for_plan(&hello, false, false, false, false).is_none());

    for (name, src) in [
        (
            "scroll",
            r#"component App
  state busy = false
  action onRefresh
    busy = true
  view
    scroll refresh=onRefresh refreshing=busy height=200
      text "Feed"
"#,
        ),
        (
            "list",
            r#"component App
  state busy = false
  state items = ["a", "b"]
  action onRefresh
    busy = true
  view
    list refresh=onRefresh refreshing=busy height=200
      for item in items key=item
        text item
"#,
        ),
        (
            "prop-only",
            r#"component App
  state busy = false
  view
    scroll refreshing=busy height=200
      text "Feed"
"#,
        ),
    ] {
        let compiled = contract::compile(src).unwrap_or_else(|e| panic!("{name}: {e:?}"));
        let plan = exact_plan::Plan::decode(&compiled.encode()).unwrap();
        assert!(exact_core_link::plan_uses_refresh(&plan), "{name}");
        assert!(
            crate::build::CapturedInputs::for_plan(&plan, false, false, false, false)
                .is_some_and(|inputs| inputs.shown),
            "{name} must enable shown native input entry"
        );
        crate::admit::admit_ios_plan(&plan, repo_root, false)
            .unwrap_or_else(|e| panic!("admit_ios_plan refused {name}: {e:?}"));
    }

    for (name, src, expected_key) in [
        (
            "non-scroll-handler",
            r#"component App
  state busy = false
  action onRefresh
    busy = true
  view
    column refresh=onRefresh
      text "Not a scroll"
"#,
            "handlers.refresh-target",
        ),
        (
            "non-scroll-prop",
            r#"component App
  state busy = true
  view
    column refreshing=busy
      text "Not a scroll"
"#,
            "prop.refreshing-target",
        ),
    ] {
        let compiled = contract::compile(src).unwrap_or_else(|e| panic!("{name}: {e:?}"));
        let plan = exact_plan::Plan::decode(&compiled.encode()).unwrap();
        assert!(!exact_core_link::plan_uses_refresh(&plan), "{name}");
        let err = crate::admit::admit_ios_plan(&plan, repo_root, false)
            .expect_err(&format!("admit_ios_plan must refuse {name}"));
        assert!(
            err.iter()
                .any(|r| r.key.as_deref() == Some(expected_key) || r.message.contains(expected_key)),
            "{name}: expected `{expected_key}` refusal, got {err:?}"
        );
    }
}

#[test]
fn page_pairing_links_only_with_snap_areas_and_recycling() {
    let plan =
        contract::compile(include_str!("../../tests/list/row_recycle/pager.contract")).unwrap();
    for (snap, row_recycle, appearance) in [
        (true, true, true),
        (false, true, true),
        (true, false, true),
        (true, true, false),
    ] {
        let mut hooks = SwiftHooks {
            snap,
            row_recycle,
            appearance,
            ..Default::default()
        };
        let mut sources = vec![];
        hooks.select_list_paint(&plan, false, &mut sources);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("PageReuse.swift")),
            snap && row_recycle && appearance
        );
    }
}

#[test]
fn only_grouped_cards_link_the_row_separator_painter() {
    for (list, expected) in [("none", false), ("inset-grouped", true)] {
        let source = format!("component App:\n  view:\n    list listStyle=\"{list}\":\n      section:\n        row:\n          text \"Trail\"\n");
        let plan = contract::compile(&source).unwrap();
        let mut hooks = SwiftHooks {
            appearance: true,
            ..Default::default()
        };
        let mut sources = vec![];
        hooks.select_list_paint(&plan, false, &mut sources);
        let mut out = String::new();
        hooks.emit(&mut out);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("GroupedLines.swift")),
            expected
        );
        assert_eq!(out.contains("struct GroupedLines"), !expected);
        assert_eq!(out.contains("exact_uikit_grouped_insets"), expected);
        assert_eq!(out.contains("struct SidebarLists"), expected);
        assert!(!sources.iter().any(|p| p.ends_with("SidebarList.swift")));
        hooks.owner.inspector = true;
        hooks.window_host = true;
        hooks.route_split = true;
        hooks.chrome_badges = true;
        for images in [false, true] {
            hooks.images = images;
            sources.clear();
            out.clear();
            hooks.select_list_paint(&plan, false, &mut sources);
            hooks.emit(&mut out);
            assert_eq!(
                sources.iter().any(|p| p.ends_with("SidebarList.swift")),
                expected
            );
            assert!(!out.contains("struct SidebarLists"));
            assert_eq!(out.contains("func currentImageSource"), expected && !images);
        }
    }
}

#[test]
fn sidebar_counts_link_only_for_count() {
    for (part, linked) in [
        (r#"time datetime=120000 format="relative""#, false),
        ("Count(value=128)", true),
    ] {
        let source = format!(
            r#"use Count from "exact:content"
component Inbox:
  view:
    list listStyle="inset-grouped":
      section:
        link href="/notes":
          text "Notes"
          {part}
"#
        );
        let plan =
            contract::compile_path_source(std::path::Path::new("app.contract"), &source).unwrap();
        let mut hooks = SwiftHooks {
            appearance: true,
            route_split: true,
            window_host: true,
            chrome_badges: true,
            ..Default::default()
        };
        hooks.owner.inspector = true;
        let mut sources = vec![];
        hooks.select_list_paint(&plan, false, &mut sources);
        assert_eq!(
            sources.iter().any(|p| p.ends_with("SidebarCount.swift")),
            linked
        );
    }
}

// Dividers and sidebar disclosures must compile even when the scene has no image records.
#[cfg(target_os = "macos")]
#[test]
fn grouped_row_lines_compile_with_and_without_image_records() {
    let root = crate::root();
    let dir = tempfile::tempdir().unwrap();
    for images in [false, true] {
        let (header, scene) =
            crate::build::scene_headers::scene_headers(false, false, true, false, images, false);
        std::fs::write(dir.path().join("Scene.h"), header).unwrap();
        std::fs::write(dir.path().join("Scene.swift"), scene).unwrap();
        let mut links = String::from(
            r#"import UIKit
final class SessionView: UIView {
  let groupedLines = GroupedLines()
  var layers: [UInt32: CALayer] = [:]
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot?
  var entryByNode: [UInt32: ExactSceneEntry] = [:]
  func style(_ id: UInt32) {}
  func chrome(_ id: UInt32) -> ExactSceneChrome? { nil }
  #if IMAGES
    func currentImageSource(_ snapshot: Snapshot, _ id: UInt32) -> String { "" }
  #endif
  func placement(_ id: UInt32) -> (UIView, CGRect)? { nil }
}
func suppressLayerActions(_ layer: CALayer) {}
"#,
        );
        let mut hooks = SwiftHooks {
            appearance: true,
            grouped_rows: true,
            route_split: true,
            window_host: true,
            chrome_badges: true,
            images,
            ..Default::default()
        };
        hooks.owner.inspector = true;
        hooks.emit_scroll_base(&mut links, "UIScrollView");
        assert_eq!(links.contains("ExactSceneImageSource"), images);
        std::fs::write(dir.path().join("Links.swift"), links).unwrap();
        let mut swiftc = std::process::Command::new("xcrun");
        swiftc
            .args(["--sdk", "iphonesimulator", "swiftc", "-typecheck"])
            .args(["-target", "arm64-apple-ios16.0-simulator", "-swift-version"])
            .args(["5", "-import-objc-header"])
            .arg(root.join("apple/include/Session.h"))
            .args(["-Xcc", "-I", "-Xcc"])
            .arg(dir.path());
        if images {
            swiftc.args(["-Xcc", "-DIMAGES", "-D", "IMAGES"]);
        }
        let out = swiftc
            .arg(root.join("apple/scene/SceneReads.swift"))
            .arg(root.join("apple/panes/SidebarList.swift"))
            .arg(root.join("apple/image-pipeline/SymbolVariantStub.swift"))
            .arg(root.join("apple/list-placement/GroupedTitle.swift"))
            .args(["Snapshot", "GroupedLines"].map(|n| root.join(format!("apple/swift/{n}.swift"))))
            .args(["Scene.swift", "Links.swift"].map(|n| dir.path().join(n)))
            .output()
            .unwrap();
        assert!(
            out.status.success(),
            "images={images}:\n{}",
            String::from_utf8_lossy(&out.stderr)
        );
    }
}

#[test]
fn release_scroll_behavior_does_not_link_appearance() {
    for behavior in ["smooth", "auto"] {
        for offset in ["", " scrollLeft=10"] {
            let source = format!(
                r#"component App:
  view:
    scroll height=100 scroll-behavior="{behavior}"{offset}:
      text "Today"
"#
            );
            let plan = contract::compile(&source).unwrap();
            let mut sources = Vec::new();
            let hooks = SwiftHooks::default();
            assert!(
                !hooks.select_appearance(&plan, false, &mut sources),
                "{sources:?}"
            );
            assert!(sources.is_empty());
        }
    }
}

#[test]
fn scroll_position_reads_require_scroll_and_native_hints() {
    for scroll in [false, true] {
        for native_hints in [false, true] {
            let mut links = String::new();
            SwiftHooks {
                scroll,
                native_hints,
                ..SwiftHooks::default()
            }
            .emit(&mut links);
            let selected = scroll && native_hints;
            assert_eq!(links.contains("revision.scroll_positions"), selected);
            assert_eq!(links.matches("struct ScrollPositionWrites").count(), 1);
            assert_eq!(links.contains("ExactSceneScrollPosition"), selected);
        }
    }
}

#[test]
fn only_generated_grouped_deletes_claim_the_next_swipe() {
    let generated = include_str!("../../tests/gestures/delete-rows/app.contract");
    let authored = r#"component App:
  state archived = false
  action archive():
    archived = true
  view:
    list listStyle="inset-grouped":
      section:
        scroll height=68 swipeContent="content" swipeTrailing="exact-swipe-delete" overflow-x="scroll" scroll-snap-type="x mandatory":
          row id="content":
            text "Breakfast"
          button "Archive" id="exact-swipe-delete" press=archive
"#;
    let groups = authored.replace(
        "swipeTrailing=\"exact-swipe-delete\"",
        "swipeTrailing=SwipeActions(ids=[\"exact-swipe-delete\"])",
    );
    let card = "component App:\n  state read = false\n  action remove:\n    read = true\n  view:\n    scroll height=400:\n      column delete=remove:\n        text \"A short story\"\n";
    let pin = 256 | 512 | (1 << 11);
    for (source, flags) in [
        (generated, vec![16, pin, pin, pin]),
        (authored, vec![0]),
        (&groups, vec![256]),
        // A card is no grouped row. Its Delete is a group that a full swipe presses.
        (card, vec![256 | 1024]),
    ] {
        let plan = contract::compile(source).unwrap();
        let plan = exact_plan::Plan::decode(&plan.encode()).unwrap();
        crate::admit::admit_ios_plan(&plan, &crate::root(), false).unwrap();
        let policies = exact_core_plan::presentation::resolve(&plan);
        let rows: Vec<_> = policies
            .iter()
            .map(|(_, p)| p)
            .filter(|p| p.grouped_edges & (1 | 256) != 0)
            .map(|p| p.grouped_edges & !15)
            .collect();
        assert_eq!(rows, flags);
        let mut hooks = SwiftHooks {
            appearance: true,
            snap: crate::selection::snap(&plan),
            ..Default::default()
        };
        let mut sources = vec![];
        hooks.select_list_paint(&plan, false, &mut sources);
        assert_eq!(crate::selection::accessibility(&plan), hooks.swipe_actions);
        let linked = |file: &str| sources.iter().any(|p| p.ends_with(file));
        assert_eq!(linked("DeleteDismissal.swift"), flags.contains(&16));
        assert_eq!(
            linked("SwipeActions.swift"),
            flags.iter().any(|f| f & 256 != 0)
        );
        let mut links = String::new();
        hooks.emit_scroll_base(&mut links, "UIScrollView");
        assert_eq!(
            links.contains("SceneScrollBase = SwipeScroll"),
            hooks.swipe_actions
        );
    }
}

#[test]
fn mount_order_links_for_overlays_and_recycled_containers() {
    let selected = |source: &str, reloadable: bool| {
        let plan = contract::compile(source).unwrap();
        let mut hooks = SwiftHooks {
            row_recycle: crate::selection::reports(&plan),
            material: exact_core_link::plan_uses_material(&plan),
            ..Default::default()
        };
        let navigation = plan.router.is_some();
        hooks.configure_window_hosts(&plan, navigation, false, false, false, reloadable);
        let mut links = String::new();
        hooks.emit(&mut links);
        (
            links.contains("func movingMountRoots("),
            links.contains("func orderMaterialMounts("),
            links.contains("func noteGlassContainerMove("),
        )
    };
    let none = (false, false, false);
    let moves = (true, false, false);
    let materials = (true, true, false);
    let groups = (true, true, true);
    let hello = include_str!("../../../../apps/hello/app.contract");
    assert_eq!(selected(hello, false), none);
    assert_eq!(selected(hello, true), moves);
    let material = include_str!("../../tests/scene_admission/material-row.contract");
    let binding = r#"backgroundMaterial=(open ? "regular" : "none")"#;
    assert_eq!(selected(material, false), materials);
    assert_eq!(selected(material, true), groups);
    assert_eq!(
        selected(&material.replace(binding, "glassGroup=4"), false),
        groups
    );
    assert_eq!(selected(&material.replace(binding, ""), false), none);
    let plain =
        "component App:\n  view:\n    column backgroundMaterial=\"regular\":\n      text \"Row\"";
    let group = plain.replace(r#"backgroundMaterial="regular""#, "glassGroup=4");
    assert_eq!(selected(plain, false), none);
    assert_eq!(selected(&group, false), none);

    let flat = r#"component App:
  state open = false
  view:
    column:
      list height=96:
        for i in range(60) key=i:
          text "Row"
"#;
    assert_eq!(selected(flat, false), none);
    let paged = flat.replace(
        "list height",
        "list virtualized=true estimated-item-height=44 height",
    );
    assert_eq!(selected(&paged, false), none);
    let tabs = format!("routes nav:\n  tab home \"/\"\n  tab search \"/search\"\n{flat}");
    assert_eq!(selected(&tabs, false), moves);
    let nested = flat.replace("text", "row:\n            text");
    assert_eq!(selected(&nested, false), moves);
    for overlay in [
        "if open:\n        column position=\"absolute\"",
        "dialog id=\"sheet\"",
        "column popover=\"auto\"",
    ] {
        let source = format!("{flat}      {overlay}:\n          text \"More\"\n");
        assert_eq!(selected(&source, false), moves, "{overlay}");
    }
}

#[test]
fn only_generated_grouped_surfaces_request_uikit_colours() {
    for (style, ground, section, expected) in [
        ("grouped", "", "", vec![32, 32, 192]),
        ("inset-grouped", "", "", vec![32, 32, 64]),
        ("plain", "", "", vec![]),
        (
            "grouped",
            r##" background-color="light-dark(#f2f2f7, #000000)""##,
            "",
            vec![32, 192],
        ),
        (
            "inset-grouped",
            "",
            r#" background-color="transparent""#,
            vec![32, 32],
        ),
    ] {
        let source = format!(
            r#"routes nav:
  home "/"
component App:
  view:
    main navigationKey=`${{top(nav).id}}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}` navigationScroll="places" position="absolute" inset=0:
          list id="places" listStyle="{style}"{ground}:
            section{section}:
              row:
                text "Trail"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let plan = exact_plan::Plan::decode(&plan.encode()).unwrap();
        use exact_core_plan::{presentation, AdmissionHost};
        let policies = presentation::resolve_for(
            &plan,
            Some(presentation::css_declaration),
            AdmissionHost::UIKit,
        );
        let actual: Vec<_> = policies
            .iter()
            .map(|(_, p)| p.grouped_edges & 224)
            .filter(|&v| v != 0)
            .collect();
        assert_eq!(actual, expected, "{source}");
    }
}

#[test]
fn grouped_sheet_paint_uses_local_traits_without_an_authored_scheme() {
    for (route, list, expected) in [
        (" modal", "grouped", true),
        (" modal", "inset-grouped", true),
        ("", "grouped", false),
        (" modal", "none", false),
    ] {
        let source = format!(
            r#"routes nav:
  home "/":
    detail "/info"{route}
component App:
  view:
    main navigationKey=`${{top(nav).id}}` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${{e.id}}` position="absolute" inset=0:
          list listStyle="{list}":
            section:
              row:
                text "Trail"
"#
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(crate::selection::colour_scopes(&plan), expected, "{source}");
    }
}

#[test]
fn only_smooth_element_reveals_at_the_end_link_the_display_link() {
    let smooth = r#"block="end", behavior="smooth""#;
    for (container, options, enabled) in [
        ("list", smooth, true),
        ("scroll", smooth, true),
        (
            "scroll",
            r#"block="end", inline="center", behavior="smooth""#,
            true,
        ),
        ("column", smooth, false),
        ("scroll", r#"block="center", behavior="smooth""#, false),
        ("list", r#"block="end", behavior="instant""#, false),
        ("list", r#"behavior="smooth""#, false),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  action reveal:
    scrollIntoView("last", {options})
  view:
    {container} height=120:
      button id="last" press=reveal:
        text "Reveal"
"#
        ))
        .unwrap();
        let mut links = String::new();
        SwiftHooks {
            scroll: crate::selection::native(&plan, "Scroll"),
            scroll_timelines: container == "scroll" && options == smooth,
            row_recycle: crate::selection::reports(&plan),
            owner: crate::build::swift_hooks::owner_policy(&plan),
            ..Default::default()
        }
        .emit(&mut links);
        assert_eq!(
            links.contains("typealias PlatformScroll = EndRevealScroll"),
            enabled,
            "{container} {options}"
        );
        assert_eq!(
            links
                .matches("extension SessionView: UIScrollViewDelegate")
                .count(),
            usize::from(container == "scroll"),
            "{container} {options}"
        );
    }
}

#[test]
fn only_a_smooth_reveal_of_a_row_links_the_motion_that_follows_it() {
    for (reveal, follows) in [
        (r#""feed", 2, behavior="smooth""#, true),
        (r#""feed", 2, block="end", behavior="smooth""#, true),
        (r#""feed", 2, behavior="smooth", offset=8"#, true),
        (r#""feed", 2, behavior="smooth", offset=lead + 8"#, true),
        (r#""feed", 2, behavior="instant""#, false),
        (r#""feed", 2, offset=lead + 8"#, false),
        (r#""feed", block="center", behavior="smooth""#, false),
        (r#""feed", block="end", behavior="smooth""#, false),
    ] {
        let plan = contract::compile(&format!(
            r#"component App
  state lead = 0
  state mode = ""
  action reveal
    mode = "smooth"
    scrollIntoView({reveal})
  view
    list id="feed" aria-label="smooth" virtualized=true height=120 estimated-item-height=40
      for row in range(3) key=row
        button "Reveal" press=reveal
"#
        ))
        .unwrap();
        let mut links = String::new();
        SwiftHooks {
            scroll: crate::selection::native(&plan, "Scroll"),
            owner: crate::build::swift_hooks::owner_policy(&plan),
            ..Default::default()
        }
        .emit(&mut links);
        assert_eq!(
            links.contains("typealias PlatformScroll = RowRevealScroll"),
            follows,
            "{reveal}"
        );
    }
}

#[test]
fn only_sibling_scrollers_or_a_reloadable_host_link_page_pans() {
    let one =
        "component App:\n  view:\n    row:\n      scroll height=120:\n        text \"Page\"\n";
    let two = format!("{one}      scroll height=120:\n        text \"Sidebar\"\n");
    for (source, reloadable, selected) in
        [(one, false, false), (one, true, true), (&two, false, true)]
    {
        let plan = contract::compile(source).unwrap();
        for scroll_touch in [true, false] {
            let mut owner = crate::build::swift_hooks::owner_policy(&plan);
            owner.reloadable = reloadable;
            let mut links = String::new();
            SwiftHooks {
                scroll: true,
                scroll_touch,
                owner,
                ..Default::default()
            }
            .emit(&mut links);
            assert_eq!(
                links.contains("class ChainScroll: ChainScrollBase"),
                selected
            );
            if selected {
                let base = if scroll_touch {
                    "SceneTapScroll"
                } else {
                    "UIScrollView"
                };
                assert!(links.contains(&format!("typealias ChainScrollBase = {base}")));
                assert!(links.contains("typealias PlatformScroll = ChainScroll"));
            }
        }
    }
}

#[test]
fn a_single_line_field_does_not_add_a_second_status_bar_target() {
    for (field, expected) in [("input", false), ("textarea", true)] {
        let plan = contract::compile(&format!(
            r#"component App:
  view:
    column navigationScroll="page":
      scroll id="page" height=120:
        {field} aria-label="Name"
"#
        ))
        .unwrap();
        assert_eq!(
            crate::build::swift_hooks::owner_policy(&plan).status_bar_ports,
            expected
        );
    }
}

#[test]
fn snap_changes_link_only_for_a_listener_on_a_snapping_plan() {
    let source = r#"component App:
  state n = 0
  action tick:
    n = n + 1
  view:
    scroll height=80 scroll-snap-type="y mandatory" HEAR:
      text `${n}` height=160 scroll-snap-align="start"
"#;
    let inert = source
        .replace("HEAR", "scrollsnapchange=tick")
        .replace(r#"scroll-snap-type="y mandatory""#, "")
        .replace(r#"scroll-snap-align="start""#, "");
    let plan = contract::compile(&inert).unwrap();
    assert!(!exact_core_plan::snap_changes(&plan));
    assert!(!crate::selection::reports(&plan));
    for binding in ["", "scrollsnapchange=tick"] {
        let plan = contract::compile(&source.replace("HEAR", binding)).unwrap();
        let listens = !binding.is_empty();
        assert_eq!(crate::selection::reports(&plan), listens);
        let inputs = crate::build::CapturedInputs::for_plan(&plan, false, true, false, false);
        assert_eq!(inputs.unwrap().shown, listens);
        let mut links = String::new();
        SwiftHooks {
            scroll: true,
            snap: true,
            row_recycle: listens,
            native_hints: true,
            owner: crate::build::swift_hooks::owner_policy(&plan),
            ..Default::default()
        }
        .emit(&mut links);
        assert_eq!(links.contains(".scrollsnapchange"), listens);
        assert_eq!(
            links.contains("typealias PlatformScroll = CompletionScroll"),
            listens
        );
        for (canvas, origin) in [(true, false), (false, true)] {
            let refusal = crate::build::sharing::command_refusal(&plan, canvas, origin);
            assert_eq!(refusal.is_some(), listens);
        }
    }
}
