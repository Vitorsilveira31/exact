use super::SwiftHooks;

#[test]
fn a_text_seed_links_the_gesture_readers_each_host_can_use_later() {
    use crate::build::{
        core_product::{Own, Selected},
        prebuilt::Recipe,
        swift_link, BuildAction, ResidentKind,
    };
    let app = crate::root().join("apple/development");
    let plan = contract::compile(include_str!("../../../development/app.contract")).unwrap();
    let pack = Recipe::LIVE;
    let core = Recipe::new(ResidentKind::Core);
    let calls = Recipe::new(ResidentKind::Calls);
    let canvas = Recipe::new(ResidentKind::Canvas);
    let canvas_calls = Recipe::new(ResidentKind::CanvasCalls);
    for (action, resident, pan, bridge) in [
        (BuildAction::LinkOwn(Own::DynamicCore), None, true, true),
        (BuildAction::Compile, Some(&pack), true, true),
        (BuildAction::Compile, Some(&core), true, true),
        (BuildAction::Compile, Some(&calls), true, true),
        (BuildAction::Compile, Some(&canvas), false, false),
        (BuildAction::Compile, Some(&canvas_calls), false, false),
        (
            BuildAction::ModuleHost(std::path::Path::new("kit"), false),
            None,
            true,
            true,
        ),
        (BuildAction::LinkOwn(Own::Core), None, false, false),
    ] {
        let own = Selected::of(&action);
        let mut sources = Vec::new();
        let mut hooks = swift_link::select_opt_in_hosts(
            &plan,
            &app,
            resident.is_some_and(|r| r.kind.draws()),
            resident.is_some(),
            own.is_dynamic_core(),
            &mut sources,
            &own,
        )
        .unwrap();
        hooks.appearance = true;
        let canvas = resident.is_some_and(|r| r.kind.draws());
        hooks.owner = crate::build::swift_hooks::owner_policy(&plan);
        hooks
            .owner
            .select_geometry(&plan, resident.is_some(), own.is_dynamic_core(), canvas);
        hooks.select_gestures(&plan, &own, resident);
        hooks.attach_optional_bridges(
            &app,
            false,
            &plan,
            resident.is_some() || own.is_dynamic_core(),
            &mut String::new(),
            &mut sources,
        );
        for (reader, expected) in [
            ("LayoutPan.swift", pan),
            ("AxisLayoutPan.swift", pan),
            ("PanSelection.swift", pan),
            ("GestureBridge.swift", bridge),
            ("AppleReorder.swift", bridge),
        ] {
            assert_eq!(
                sources.iter().any(|path| path.ends_with(reader)),
                expected,
                "{reader}"
            );
        }
        let mut links = String::new();
        hooks.emit(&mut links);
        assert_eq!(links.contains("return LayoutPan"), pan);
        assert_eq!(links.contains("ExactGestureBridge.sync("), bridge);
        assert_eq!(links.contains("func hasReorderGrips("), bridge);
        assert_eq!(links.contains("func dispatchGestureCommit("), bridge);
        assert_eq!(hooks.gesture_commits, bridge);
    }
}

#[test]
fn new_paint_inherits_a_transform_only_in_products_with_both_layers() {
    for (transform, gestures, motion) in [
        (false, false, false),
        (true, false, false),
        (false, true, false),
        (false, false, true),
    ] {
        for appearance in [false, true] {
            let mut links = String::new();
            SwiftHooks {
                appearance,
                transform,
                gestures,
                motion,
                ..SwiftHooks::default()
            }
            .emit(&mut links);
            assert_eq!(
                links.contains("func presentsTransforms("),
                appearance && (transform || gestures || motion)
            );
        }
    }
}

#[test]
fn a_gesture_releases_the_box_presenter_only_when_linked() {
    for transform in [false, true] {
        let mut links = String::new();
        SwiftHooks {
            gestures: true,
            transform,
            ..SwiftHooks::default()
        }
        .emit(&mut links);
        let face = links.split_once("func gestureFace(").unwrap().1;
        let (before, _) = face.split_once("ExactGestureBridge.sync(").unwrap();
        assert_eq!(
            before.contains("TransformHost.attached(to: self)?.release(id)"),
            transform
        );
    }
}

#[test]
fn outer_shadows_follow_opacity_with_or_without_motion() {
    for (motion, box_shadow) in [(false, false), (true, false), (false, true), (true, true)] {
        let mut links = String::new();
        SwiftHooks {
            motion,
            box_shadow,
            ..SwiftHooks::default()
        }
        .emit(&mut links);
        assert_eq!(links.contains("func outerShadowLayers("), box_shadow);
    }
}

#[test]
fn gesture_samples_and_motion_channels_link_only_together() {
    for (gestures, motion) in [(false, false), (true, false), (false, true), (true, true)] {
        let mut links = String::new();
        SwiftHooks {
            gestures,
            motion,
            scroll_timelines: motion,
            ..SwiftHooks::default()
        }
        .emit(&mut links);
        assert_eq!(links.contains("func gestureDragOffset("), motion);
        assert_eq!(
            links.contains("GestureSessionHost.photo("),
            gestures && motion
        );
        assert_eq!(links.contains("func gestureMotionPose("), motion);
        assert_eq!(links.contains("func gestureMotionTarget("), motion);
        assert_eq!(links.contains("func gestureMotionVisual("), gestures);
        assert_eq!(
            links.contains("GestureSessionHost.sample("),
            gestures && motion
        );
        assert_eq!(links.contains(".gestureVisual("), gestures && motion);
        let stub = "func followDragTimeline(_: SessionView?";
        assert_eq!(links.contains(stub), gestures);
    }
}

#[test]
fn box_shadow_transform_hook_is_emitted_only_when_selected() {
    let mut plain = String::new();
    SwiftHooks::default().emit(&mut plain);
    assert!(!plain.contains("syncBoxShadowTransformHook"));
    assert!(!plain.contains("BoxShadow"));

    let mut wired = String::new();
    SwiftHooks {
        box_shadow: true,
        ..SwiftHooks::default()
    }
    .emit(&mut wired);
    assert!(wired.contains(
        "@MainActor @inline(__always) func syncBoxShadowTransformHook(_ view: SessionView, _ id: UInt32, _ transform: CATransform3D) { view.syncBoxShadowTransform(id, transform) }"
    ));
    assert!(!wired.contains("syncGestureShadow"));
    for box_shadow in [false, true] {
        let mut links = String::new();
        SwiftHooks {
            gestures: true,
            box_shadow,
            ..SwiftHooks::default()
        }
        .emit(&mut links);
        let (_, sample) = links.split_once("func syncGestureShadow(").unwrap();
        assert_eq!(
            sample.contains("sessionView?.syncBoxShadowTransform(id, transform)"),
            box_shadow
        );
    }
}

#[test]
fn only_gesture_products_with_commit_handlers_dispatch_to_native_input() {
    for gestures in [false, true] {
        for gesture_commits in [false, true] {
            let mut links = String::new();
            SwiftHooks {
                gestures,
                gesture_commits,
                ..Default::default()
            }
            .emit(&mut links);
            let dispatch = gestures && gesture_commits;
            assert_eq!(links.contains("var gestureCommit:"), gestures);
            assert_eq!(links.contains("func dispatchGestureCommit("), dispatch);
            assert_eq!(
                links.matches("self?.dispatchGestureCommit(").count(),
                usize::from(dispatch)
            );
        }
    }
}

#[test]
fn only_reorder_and_reloadable_gestures_link_the_grip_host() {
    for (view, gesture, reorder) in [
        ("view", false, false),
        (r#"view gesture="long-press""#, true, false),
        (r#"view heightDragFor="sheet""#, true, false),
        (r#"view reorderFor="cards""#, true, true),
        (
            r#"list id="cards" display="flex" flex-wrap="wrap" reorderdrop=moved:
      for card in cards key=card:
        column width=100 height=100:
          button "Move" reorderFor="cards" touch-action="none" aria-label=card"#,
            true,
            true,
        ),
        (
            r#"list id="cards" virtualized=true height=200 reorderdrop=moved:
      for card in cards key=card:
        text card"#,
            true,
            true,
        ),
        (
            r#"list id="cards" virtualized=true height=200 bind=chosen reorderdrop=grouped:
      for card in cards key=card:
        text card"#,
            true,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state cards = ["a", "b"]
  state chosen: string[] = []
  state last = ""
  action moved(item: string, before: string?):
    last = item
  action grouped(keys: string[], before: string?):
    last = keys.join(" ")
  view:
    {view}
"#
        ))
        .unwrap();
        for reloadable in [false, true] {
            let mut hooks = SwiftHooks {
                gestures: super::super::needs_gesture_bridge(&plan),
                ..Default::default()
            };
            let mut sources = Vec::new();
            hooks.attach_optional_bridges(
                &crate::root(),
                false,
                &plan,
                reloadable,
                &mut String::new(),
                &mut sources,
            );
            let linked = |file: &str| sources.iter().any(|path| path.ends_with(file));
            assert_eq!(linked("GestureBridge.swift"), gesture);
            let grips = gesture && (reloadable || reorder);
            assert_eq!(linked("GestureEvents.swift"), gesture);
            assert_eq!(linked("AppleReorder.swift"), grips);
            assert_eq!(linked("ReorderGesture.swift"), grips);
            assert_eq!(linked("NoReorder.swift"), gesture && !grips);
            let group = grips && (reloadable || view.contains("bind="));
            assert_eq!(linked("ReorderSelection.swift"), group);
            assert_eq!(
                linked("ReorderTiles.swift"),
                grips && (reloadable || view.contains("flex-wrap"))
            );
        }
    }
}

#[test]
fn reorder_looks_up_the_owning_modal_only_with_navigation() {
    for (window_host, root) in [(false, "self"), (true, "modals.reorderView(layer) ?? self")] {
        let mut links = String::new();
        SwiftHooks {
            gestures: true,
            window_host,
            ..Default::default()
        }
        .emit(&mut links);
        assert!(links.contains(&format!(
            "func reorderView(_ layer: CALayer?) -> UIView {{ {root} }}"
        )));
    }
}

#[test]
fn grouped_paint_changes_only_the_selected_reorder_and_sheet_hooks() {
    for (opacity, grouped) in [
        ("", false),
        ("-exact-press-opacity=0.5", false),
        ("opacity=0.5", true),
        ("opacity=(busy ? 0.6 : 1)", true),
    ] {
        let plan = contract::compile(&format!(
            r#"component App
  state busy = false
  action toggle
    busy = !busy
  view
    button press=toggle background-color="blue" {opacity}
      text "Add to cart"
"#
        ))
        .unwrap();
        let hooks = SwiftHooks {
            appearance: true,
            gestures: true,
            window_host: true,
            modal_sheets: true,
            route_detents: vec![(1, vec!["fit-content".into()])],
            group_opacity: crate::selection::group_opacity(&plan),
            ..Default::default()
        };
        let mut links = String::new();
        hooks.emit(&mut links);
        let paint = if grouped {
            "independentPaint(id)"
        } else {
            "layers[id]"
        };
        assert!(
            links.contains(&format!(
                "func reorderPaintLayer(_ id: UInt32) -> CALayer? {{ {paint} }}"
            )),
            "{opacity}"
        );
        assert!(
            links.contains(&format!(
                "let paint = host.{paint} ?? host.views[id]?.layer ?? comingPaint(host, id)"
            )),
            "{opacity}"
        );
    }
}

#[test]
fn every_page_continues_its_colour_and_only_a_bar_follows_it() {
    for (modal_sheets, page_grounds, appearance, chrome_badges, grouped_rows) in [
        (true, true, true, true, true),
        (true, false, true, true, false),
        (true, false, true, false, false),
        (true, true, false, false, false),
        (false, true, true, true, false),
        (false, false, true, true, false),
    ] {
        let hooks = SwiftHooks {
            window_host: true,
            modal_sheets,
            page_grounds,
            appearance,
            chrome_badges,
            grouped_rows,
            route_detents: vec![(2, vec!["medium".into(), "large".into()])],
            ..Default::default()
        };
        let mut output = String::new();
        hooks.emit(&mut output);
        let sheets = modal_sheets && appearance;
        let pages = page_grounds && appearance;
        let painted = sheets || pages;
        assert_eq!(output.contains("func applyFitSheetGround"), painted);
        assert_eq!(output.contains("func routeGround(_ host"), painted);
        assert_eq!(output.contains("func sheetMaterial("), sheets);
        assert_eq!(output.contains("func stackGround(_ host"), pages);
        assert_eq!(output.contains("func syncClock(_ screen"), pages);
        assert_eq!(output.contains("class ClockScreen: LaunchScreen"), pages);
        assert_eq!(
            output.contains("func barInk("),
            pages || (sheets && chrome_badges)
        );
        assert_eq!(output.contains("if entry.modal_group == 0"), pages);
        assert_eq!(
            output.contains("{ paintFitSheet(view, id) }"),
            pages,
            "a page asks again when its bars take their place"
        );
        // An empty split pane takes the colour of its component.
        assert_eq!(output.contains("    id = page\n"), pages);
        assert_eq!(
            output.contains("root.presentation != ScenePresentation.inspector.rawValue\n  else"),
            sheets
        );
        assert_eq!(
            output.contains("var area = host.entryContent(entry)"),
            painted
        );
        assert_eq!(output.contains("func barGround("), painted && chrome_badges);
        assert_eq!(
            output.contains("host.refreshBarGround(page, id)"),
            painted && chrome_badges
        );
        assert_eq!(
            output.contains("(entry.modal_group == 0 ? nil : groupedSheetGround(host, id))"),
            painted && grouped_rows
        );
    }
}

#[test]
fn a_dialog_sheet_continues_its_surface_only_in_an_app_with_dialogs_and_paint() {
    for (alerts, appearance) in [(true, true), (true, false), (false, true)] {
        let mut links = String::new();
        SwiftHooks {
            alerts,
            appearance,
            ..Default::default()
        }
        .emit(&mut links);
        let linked = alerts && appearance;
        assert_eq!(links.contains("func applyFitSheetGround"), linked);
        assert_eq!(links.contains("host.dialogues.sheetContent(id)"), linked);
        assert!(!links.contains("host.modals.navigation"));
    }
}

#[test]
fn displayed_exits_link_only_for_shadows_or_scroll_edges_with_exits() {
    use crate::build::{core_product::Selected, swift_link::select_opt_in_hosts, BuildAction};
    let shadow = r#"box-shadow="0 4px 12px #000000""#;
    let edge = r#"-exact-scroll-edge-effect-style="top hard""#;
    let exit = r#"-exact-exit-animation="away 1s linear""#;
    let enter = r#"animation="away 1s linear""#;
    for (effect, animation, expected) in [
        ("", exit, false),
        (edge, "", false),
        (edge, enter, false),
        (edge, exit, true),
        (shadow, enter, false),
        (shadow, exit, true),
    ] {
        let plan = contract::compile(&format!(
            r#"keyframes away:
  from opacity=1
  to opacity=0
component App:
  view:
    column {animation}:
      scroll height=160 {effect}:
        text "Title"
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
        assert_eq!(
            sources.iter().any(|s| s.ends_with("ShadowExit.swift")),
            expected,
            "{effect} {animation}"
        );
    }
}

#[test]
fn keyframe_shadows_link_only_for_motion_with_outer_shadows() {
    use crate::build::{core_product::Selected, swift_link::select_opt_in_hosts, BuildAction};
    let outer = r#"box-shadow="0 4px 12px #000000""#;
    let inset = r#"box-shadow="inset 0 4px 12px #000000""#;
    let conditional = r#"box-shadow=(on ? "none" : "0 4px 12px #000000")"#;
    let sunken = "class=(on ? Sunken : Flat)";
    let raised = "class=(on ? Raised : Flat)";
    let motion = r#"animation="away 1s linear infinite""#;
    let optional = "class=(on ? Still : Flat)";
    let exit = r#"-exact-exit-animation="away 1s linear""#;
    for (shadow, animation, reloadable, expected) in [
        ("", motion, false, false),
        (outer, "", false, false),
        (inset, motion, false, false),
        (outer, motion, false, true),
        (conditional, motion, false, true),
        (sunken, motion, false, false),
        (raised, motion, false, true),
        (outer, exit, false, false),
        (outer, optional, false, false),
        (
            "box-shadow=\"0 4px 12px #000000\":\n      column width=8 height=8",
            motion,
            false,
            false,
        ),
        ("", "", true, true),
    ] {
        let plan = contract::compile(&format!(
            r#"keyframes away:
  0%, 100% translate="140px 0"
style Sunken:
  box-shadow="inset 0 4px 12px #000000"
style Raised:
  box-shadow="0 4px 12px #000000"
style Still:
  animation="none"
style Flat:
  opacity=1
component App:
  state on = false
  view:
    column width=80 height=80 {shadow} {animation}
"#
        ))
        .unwrap();
        let mut sources = Vec::new();
        select_opt_in_hosts(
            &plan,
            &crate::root().join("apps/hello"),
            false,
            false,
            reloadable,
            &mut sources,
            &Selected::of(&BuildAction::Link),
        )
        .unwrap();
        assert_eq!(
            sources.iter().any(|s| s.ends_with("ShadowKeyframes.swift")),
            expected,
            "{shadow} {animation} reloadable={reloadable}"
        );
    }
}

#[test]
fn only_position_readers_project_the_lift() {
    use crate::build::{
        core_product::{Own, Selected},
        BuildAction,
    };
    let own = Selected::of(&BuildAction::LinkOwn(Own::Core));
    let check = |plan: &exact_plan::Plan, reads: bool| {
        let mut hooks = SwiftHooks::default();
        hooks.select_gestures(plan, &own, None);
        let mut links = String::new();
        hooks.emit(&mut links);
        assert_eq!(links.contains("touch.location(in: target)"), reads);
        assert!(links.contains("func tapPositions("));
    };
    let photos = include_str!("../../../../contract/tests/fixtures/tap-positions.contract");
    check(&contract::compile(photos).unwrap(), true);
    for (handler, reads) in [("zoom(1)", false), ("zoom", true)] {
        let action = if reads { "e: TapEvent" } else { "n: number" };
        let value = if reads { "e.offsetX" } else { "n" };
        let plan = contract::compile(&format!(
            r#"component App:
  state x = 0
  action zoom({action}):
    x = {value}
  view:
    box gesture="tap(taps=2)" dblclick={handler}
"#
        ))
        .unwrap();
        check(&plan, reads);
    }
}

#[test]
fn only_a_press_that_reads_the_record_links_the_touch_sample() {
    let mut plain = None;
    for (params, value, reads) in [
        ("", "1", false),
        ("e: MouseEvent", "1", false),
        ("e: MouseEvent", "e.clientX", true),
        ("e: MouseEvent", "e.offsetY", true),
        ("e: MouseEvent", r#"e.pointerType == "touch" ? 1 : 0"#, true),
        (
            "e: MouseEvent",
            r#"e.getModifierState("CapsLock") ? 1 : 0"#,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state y = 0\n  action pick({params}):\n    y = {value}\n  view:\n    button \"Chart\" press=pick\n"
        )).unwrap();
        let mut hooks = SwiftHooks {
            button: true,
            ..Default::default()
        };
        hooks.select_event_fields(&plan, false);
        let mut links = String::new();
        hooks.emit(&mut links);
        assert_eq!(links.contains("touch.location(in: control)"), reads);
        assert_eq!(links.contains("event.allTouches"), reads);
        assert_eq!(links.contains("override func accessibilityActivate"), reads);
        assert_eq!(
            links.contains("let sendsPressPointer = true"),
            value.contains("pointerType")
        );
        assert_eq!(
            links.contains("let sendsPressCaps = true"),
            value.contains("CapsLock")
        );
        if !reads {
            assert_eq!(&links, plain.get_or_insert_with(|| links.clone()));
        }
    }
}

#[test]
fn a_gesture_on_an_unpainted_box_links_the_views_that_receive_it() {
    let app = |attributes: &str| {
        format!("component App:\n  state n = 0\n  action add:\n    n = n + 1\n  view:\n    box height=80{attributes}:\n      text `${{n}}`\n")
    };
    for (attributes, linked) in [
        ("", false),
        (r#" gesture="swipe(right)" swiperight=add"#, true),
    ] {
        let plan = contract::compile(&app(attributes)).unwrap();
        assert!(!crate::selection::appearance(&plan));
        let own = crate::build::core_product::Selected::of(&crate::build::BuildAction::LinkOwn(
            crate::build::core_product::Own::Core,
        ));
        let mut hooks = SwiftHooks::default();
        hooks.select_gestures(&plan, &own, None);
        let mut sources = Vec::new();
        assert_eq!(hooks.select_appearance(&plan, false, &mut sources), linked);
        assert_eq!(sources.iter().any(|p| p.ends_with("Style.swift")), linked);
    }
}

#[test]
fn only_alpha_shadows_link_filter_layers() {
    use crate::build::{core_product::Selected, swift_link::select_opt_in_hosts, BuildAction};
    for (style, box_host, alpha) in [
        (r#"filter="blur(4px)""#, false, false),
        (r#"box-shadow="0 1px red""#, true, false),
        (r#"text-shadow="0 1px red""#, true, true),
        (r#"filter="drop-shadow(0 2px accent)""#, true, true),
    ] {
        let plan = contract::compile(&format!(
            "theme:\n  accent = \"#123456\"\ncomponent App:\n  view:\n    text \"7\" background-color=\"white\" {style}\n"
        ))
        .unwrap();
        let mut sources = Vec::new();
        let own = Selected::of(&BuildAction::Link);
        let mut hooks = select_opt_in_hosts(
            &plan,
            &crate::root().join("apps/hello"),
            false,
            false,
            false,
            &mut sources,
            &own,
        )
        .unwrap();
        hooks.select_plan_readers(&plan, &own, false);
        assert_eq!(hooks.group_opacity, alpha, "{style}");
        let mut links = String::new();
        hooks.emit(&mut links);
        assert_eq!(links.contains("struct AlphaShadow {"), box_host && !alpha);
        hooks.select_foreground_blur(&plan, false, &mut links, &mut sources);
        for (file, expected) in [
            ("BoxShadowHost.swift", box_host),
            ("ForegroundBlur.swift", style.contains("blur(")),
            ("AlphaShadows.swift", alpha),
        ] {
            assert_eq!(
                sources.iter().any(|s| s.ends_with(file)),
                expected,
                "{style} {file}"
            );
        }
    }
}

#[test]
fn gestures_select_measurement_and_feedback_independently() {
    use crate::build::{
        core_product::{Own, Selected},
        BuildAction,
    };
    for (gesture, measures, plays, changes) in [
        (r#""swipe(left, knee=25%, commit=200)""#, true, true, false),
        (
            r#""swipe(left, knee=64)" swipeleft=act"#,
            false,
            true,
            false,
        ),
        (r#""swipe(left, haptic=none)""#, false, false, false),
        (r#""swipe(left, haptic=both)""#, false, true, false),
        (
            r#""tap(taps=2)" data-help="haptic=both""#,
            false,
            false,
            false,
        ),
        (
            r#"(n == 1 ? "swipe(left)" : "swipe(right)") data-help="haptic=both""#,
            false,
            true,
            false,
        ),
        (
            r#"(n == 1 ? "swipe(left, haptic=both)" : "swipe(left, haptic=none)")"#,
            false,
            true,
            true,
        ),
        (
            r#"(n == 1 ? "swipe(left, haptic=both)" : "swipe(right, haptic=both)")"#,
            false,
            true,
            false,
        ),
        (
            r#"`swipe(left, haptic=${n == 1 ? "both" : "none"})`"#,
            false,
            true,
            true,
        ),
        (
            r#"(n == 1 ? "swipe(left, haptic=both), swipe(right, haptic=both)" : "swipe(left, haptic=both), swipe(right, haptic=none)")"#,
            false,
            true,
            true,
        ),
        (r#""tap(taps=2)" dblclick=act"#, false, false, false),
        (r#""long-press""#, false, true, false),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state n = 0\n  action act:\n    n = 1\n  view:\n    box gesture={gesture}\n"
        ))
        .unwrap();
        let mut hooks = SwiftHooks::default();
        hooks.select_gestures(&plan, &Selected::of(&BuildAction::LinkOwn(Own::Core)), None);
        let mut links = String::new();
        hooks.emit(&mut links);
        assert!(links.contains("func measureKnee("));
        assert_eq!(
            links.contains("HapticFeedback.forSession"),
            plays,
            "{gesture}"
        );
        assert_eq!(
            links.contains("let changesSwipeCues = true"),
            changes,
            "{gesture}"
        );
        assert_eq!(
            links.contains("exact_gesture_measure("),
            measures,
            "{gesture}"
        );
    }
}

#[test]
fn only_a_shared_background_links_descendant_tracking() {
    use crate::build::{core_product::Selected, swift_link::select_opt_in_hosts, BuildAction};
    for (state, reloadable, expected) in [
        ("active", false, false),
        ("has(:active)", false, true),
        ("active", true, true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    row:\n      :{state}:\n        background-color=\"red\"\n      button \"Go\"\n"
        )).unwrap();
        let mut sources = Vec::new();
        select_opt_in_hosts(
            &plan,
            &crate::root().join("apps/hello"),
            false,
            false,
            reloadable,
            &mut sources,
            &Selected::of(&BuildAction::Link),
        )
        .unwrap();
        let links = |file: &str| sources.iter().any(|path| path.ends_with(file));
        assert!(links("MotionHost.swift"));
        assert_eq!(links("SharedPress.swift"), expected);
    }
}

#[test]
fn inset_clip_shares_one_activation_per_control_with_press_detail() {
    for (press_detail, press_activation) in [(false, false), (true, true), (false, true)] {
        let hooks = SwiftHooks {
            appearance: true,
            button: true,
            text_controls: true,
            inset_clip: true,
            press_detail,
            press_activation,
            ..Default::default()
        };
        let mut links = String::new();
        hooks.emit(&mut links);
        for class in ["SceneControl", "SceneButton", "TextControl"] {
            let method = format!("extension {class} {{\n  override func accessibilityActivate()");
            assert_eq!(links.matches(&method).count(), 1, "{class}");
        }
        assert_eq!(links.contains("guard hasLeafClip(self)"), !press_activation);
        assert!(links.contains("leafClipContains(self, point)"));
    }
}

#[test]
fn a_button_with_a_menu_has_one_activation_that_opens_it_first() {
    let menu = include_str!("../../../swift/ButtonMenu.swift");
    assert!(!menu.contains("override func accessibilityActivate"));
    for (inset_clip, press_activation) in [(false, false), (true, false), (false, true)] {
        let hooks = SwiftHooks {
            button: true,
            button_menus: true,
            inset_clip,
            press_activation,
            ..Default::default()
        };
        let mut links = String::new();
        hooks.emit(&mut links);
        let method = "extension SceneButton {\n  override func accessibilityActivate() -> Bool {\n    if opensButtonMenu(self) { return true }\n";
        assert_eq!(links.matches(method).count(), 1);
        assert_eq!(links.matches("opensButtonMenu").count(), 1);
    }
}
