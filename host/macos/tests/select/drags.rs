//! Drags, drops and reorders link only what the plan uses.
use super::*;

#[test]
fn seeded_reorder_links_require_a_grip_and_a_drop_handler() {
    let config = MacosAppConfig::defaults_for("tasks");
    let grip = r#"reorderFor="tasks""#;
    let drop = "reorderdrop=moveTask";
    for (handle, listener, enabled) in [
        (grip, drop, true),
        (grip, "", false),
        (r#"cursor="grab""#, drop, false),
        ("", "", false),
        (grip, r#"reorderGroup="board" reorderdrop=moveTask"#, false),
        (
            grip,
            r#"reorderGroup=(tasks.length > 1 ? "board" : "") reorderdrop=moveTask"#,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state tasks = ["a", "b"]
  action moveTask(item: string, before: string?):
    tasks = [item]
  view:
    list id="tasks" virtualized=true {listener} height=80 estimated-item-height=40:
      for item in tasks key=item:
        row height=40:
          box {handle} touch-action="none" width=20 height=20
          text item
"#
        ))
        .unwrap();
        for release in [false, true] {
            let selected = select_for_plan(&plan, &config, release);
            let (header, swift) = emit_links(&selected);
            assert_eq!(selected.archive_plan.gestures, enabled);
            assert_eq!(
                swift.contains("typealias AppPointerInput = GestureSessionHost"),
                enabled
            );
            assert_eq!(
                header.contains("exact_gesture_reorder_step_pointer"),
                enabled
            );
            assert_eq!(
                swift.contains("exact_gesture_reorder_step_pointer"),
                enabled
            );
            if enabled {
                assert!(selected.scroll && selected.pointer && selected.native_hints);
                assert!(selected.captured.is_some_and(|c| c.shown));
            }
        }
    }
}

#[test]
fn a_swipe_and_a_reorder_list_select_the_gesture_runtime_on_their_own() {
    let config = MacosAppConfig::defaults_for("tasks");
    let swipe = r#"gesture="swipe(left)" swipeleft=done"#;
    let grip = r#"reorderFor="tasks""#;
    for (row, handle, swipes, reorders, input) in [
        ("", "", false, false, "MacPointerInput"),
        ("hover=over", "", false, false, "MacPointerInput"),
        (
            r#"gesture="swipe(left)""#,
            "",
            false,
            false,
            "MacPointerInput",
        ),
        (
            r#"gesture="tap(taps=2)" pan=shift panrelease=shift"#,
            "",
            false,
            false,
            "MacPointerInput",
        ),
        (
            r#"gesture="long-press" longpress=done"#,
            "",
            true,
            false,
            "MacSwipeInput",
        ),
        (swipe, "", true, false, "MacSwipeInput"),
        (
            r#"gesture="swipe(left, haptic=none)" swipeleft=done"#,
            "",
            true,
            false,
            "MacSwipeInput",
        ),
        (
            r#"gesture="swipe(left, haptic=both)" swipeleft=done"#,
            "",
            true,
            false,
            "MacSwipeInput",
        ),
        ("", grip, false, true, "GestureSessionHost"),
        (swipe, grip, true, true, "MacSwipeInput"),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state tasks = ["a", "b"]
  action shift(x: number, y: number):
    tasks = []
  action done:
    tasks = []
  action over(inside: bool):
    tasks = []
  action move(item: string, before: string?):
    tasks = [item]
  view:
    list id="tasks" virtualized=true reorderdrop=move height=80 estimated-item-height=40:
      for item in tasks key=item:
        row height=40 {row}:
          box {handle} width=20 height=20
          text item
"#
        ))
        .unwrap();
        let selected = select_for_plan(&plan, &config, true);
        let (_, swift) = emit_links(&selected);
        assert_eq!(selected.archive_plan.gestures, swipes || reorders);
        assert_eq!(selected.archive_plan.mac_swipes, swipes);
        assert_eq!(swift.contains("class MacSwipeInput"), swipes);
        assert_eq!(
            swift.contains("class MacHoldClock"),
            row.contains("longpress")
        );
        assert_eq!(
            swift.contains("NSHapticFeedbackManager.defaultPerformer"),
            row.contains("haptic=both")
        );
        assert_eq!(swift.contains("class ReorderPreview"), reorders);
        assert_eq!(
            swift.contains("macSwipes(snapshot"),
            swift.contains("func macSwipes(")
        );
        assert!(swift.contains(&format!("typealias AppPointerInput = {input}\n")));
    }
}

#[test]
fn only_external_destinations_link_the_system_drag_and_copy_actions() {
    let config = MacosAppConfig::defaults_for("links");
    for (href, external) in [
        (r#""/guide""#, false),
        (r#""https://example.org/guide""#, true),
        (r#""mailto:help@example.org""#, true),
        (r#"(remote ? "https://example.org/guide" : "/guide")"#, true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state remote = false\n  view:\n    link \"Guide\" href={href}\n"
        ))
        .unwrap();
        let selected = select_for_plan(&plan, &config, true);
        let (_, links) = emit_links(&selected);
        assert_eq!(links.contains("class MacLinkControl:"), external, "{href}");
        // The window asks for a Control-click's menu before the link takes the press.
        let routed = links.contains("host.routePointer(event, from: self)");
        assert_eq!(routed, external, "{href}");
        assert!(!links.contains("struct LinkOffer"));
    }
}

#[test]
fn spring_link_destination_and_source_are_independently_opt_in() {
    let controls = include_str!("../../swift/Controls.swift");
    let spring = include_str!("../../swift/SpringLinks.swift");
    assert!(controls.contains("wasPressed && acceptsPointerPress(at: event.locationInWindow)"));
    assert!(spring.contains("acceptsPointerPress(at: point)"));
    let config = MacosAppConfig::defaults_for("apple-navigation");
    let drag = r#"draggable=true dataTransfer=DataTransfer(text="Landmark")"#;
    for (attr, dwell, lift) in [
        ("".to_string(), false, false),
        ("springload=true".to_string(), true, false),
        (drag.to_string(), false, true),
        (r#"draggable=true dataTransfer=DataTransfer(files=["app:/tmp/a.pdf"], names=["A.pdf"])"#.to_string(), false, true),
        (format!("springload=true {drag}"), true, true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    link href=\"/items\" {attr}:\n      text \"Items\"\n"
        ))
        .unwrap();
        let selected = select_for_plan(&plan, &config, true);
        let (_, links) = emit_links(&selected);
        assert_eq!(links.contains("NSSpringLoadingDestination"), dwell);
        assert!(!links.contains(".exactLocalItem"));
        assert!(!selected.archive_plan.link_drags, "{attr}");
        assert!(!links.contains("class MacLinkControl:"));
        assert_eq!(links.contains("NSDraggingSource"), lift);
        assert_eq!(links.contains("struct LinkOffer"), lift);
        assert_eq!(links.contains("fclonefileat"), attr.contains("files="));
        assert_eq!(links.contains("NSFilePromiseProvider"), attr.contains("files="));
        assert!(!links.contains("as? LinkSource"));
    }
}

#[test]
fn local_drop_loads_without_a_field() {
    let config = MacosAppConfig::defaults_for("apple-navigation");
    let plan = contract::compile(r#"
component App:
  state value = ""
  action accept(e: DragEvent):
    value = e.items.map((it) => it.data).join(",")
  view:
    column:
      link href="/items" draggable=true dataTransfer=DataTransfer(type="x-exact/item", data="42", effectAllowed="move"):
        text "Peak"
      view dropAccept="x-exact/item" drop=accept:
        text value
"#).unwrap();
    let selected = select_for_plan(&plan, &config, true);
    assert!(!selected.field);
    let (_, links) = emit_links(&selected);
    assert!(links.contains("as? LinkSource"));
    assert!(selected.archive_plan.link_drags && !selected.archive_plan.drag_results);
    assert!(links.contains(".exactLocalItem"));
    assert!(!links.contains("struct PickedFiles"));
    assert!(links.contains("registerForDraggedTypes"));
}

#[test]
fn sheet_drag_registration_requires_a_destination_and_a_sheet() {
    let config = MacosAppConfig::defaults_for("Inbox");
    let plain = include_str!("../mail/fullscreen.contract").replace(" fullscreen", " modal");
    let fields = include_str!("../mail/navigation.contract");
    let both = include_str!("../mail/spring.contract");
    let cards = both
        .lines()
        .filter(|line| {
            !line.trim_start().starts_with("input ") && !line.trim_start().starts_with("textarea ")
        })
        .collect::<Vec<_>>()
        .join("\n");
    let pushes = both.replace(" modal\n", "\n");
    for (source, sheet, destination) in [
        (plain.as_str(), true, false),
        (fields, true, true),
        (&cards, true, true),
        (both, true, true),
        (&pushes, false, true),
    ] {
        let plan = contract::compile(source).unwrap();
        let selected = select_for_plan(&plan, &config, true);
        assert_eq!(selected.field || selected.local_drops, destination);
        let (_, links) = emit_links(&selected);
        assert_eq!(links.contains("final class AppRoutePane"), sheet);
        assert_eq!(
            links.contains("reportSheet"),
            sheet && selected.native_chain
        );
        assert_eq!(
            links.contains("host.registeredDraggedTypes"),
            sheet && destination
        );
    }
}

#[test]
fn finder_drop_registers_a_destination_without_a_drag_source() {
    let config = MacosAppConfig::defaults_for("files");
    let plan = contract::compile(
        r#"
component App:
  state names = ""
  action receive(e: DragEvent):
    names = e.files.map(f => f.name).join(",")
  view:
    column dropAccept="x-exact/file" drop=receive:
      text names
"#,
    )
    .unwrap();
    let selected = select_for_plan(&plan, &config, true);
    assert!(!selected.field && !selected.drag_links);
    let (_, links) = emit_links(&selected);
    assert!(links.contains("registerForDraggedTypes") && links.contains(".fileURL"));
    assert!(!links.contains(".exactLocalItem"));
    assert!(links.contains("struct PickedFiles") && selected.native_events);
    assert!(!links.contains("struct LinkOffer") && !links.contains("services.registerPickedFiles"));

    // The engine reads the list of files only for an app with a file target.
    for (accepted, linked) in [
        ("x-exact/file", true),
        ("text/csv,.csv", true),
        ("image/*", true),
        ("files", true),
        ("x-exact/landmark", false),
    ] {
        let source = format!(
            r#"
component App:
  state types = ""
  action receive(e: DragEvent):
    types = e.types.join(",")
  view:
    column dropAccept="{accepted}" drop=receive:
      text types
"#
        );
        let plan = contract::compile(&source).unwrap();
        let (_, args) = exact_macos::build::preview_recipe_args(&plan, &config, true).unwrap();
        assert_eq!(
            args.join(" ").contains("exact_mac_file_drops"),
            linked,
            "{accepted}"
        );
    }
}
