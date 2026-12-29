//! Drags, drops and reorders link only what the app uses.
use super::*;

fn check_drag_hooks(plan: &exact_plan::Plan, drag: bool, drop: bool) {
    let mut links = String::new();
    let hooks = SwiftHooks {
        hrefs: crate::selection::hrefs(plan),
        drag_links: crate::selection::drag_links(plan),
        drag_files: crate::selection::drag_files(plan),
        local_drops: crate::selection::local_drops(plan),
        file_drops: crate::selection::file_drops(plan),
        appearance: true,
        ..Default::default()
    };
    if drop {
        assert!(hooks.reads_input_rows() && hooks.needs_native_hints(plan));
    }
    if hooks.file_drops {
        assert!(hooks.needs_shown_input(false));
        assert!(hooks.select_appearance(plan, false, &mut Vec::new()));
    }
    hooks.emit(&mut links);
    assert_eq!(
        links.contains("fclonefileat"),
        crate::selection::drag_files(plan)
    );
    assert_eq!(
        links.contains("registerFileRepresentation("),
        hooks.drag_files
    );
    assert_eq!(links.contains("UIDragInteractionDelegate"), drag);
    assert_eq!(links.contains("UIDropInteractionDelegate"), drop);
    assert_eq!(links.contains("struct DropPath"), drop);
    assert_eq!(links.contains("struct FileDropFilter"), hooks.file_drops);
    assert_eq!(links.contains("func localDropHit("), drop);
}

#[test]
fn draggable_link_is_opt_in() {
    for (attr, expected) in [
        (
            r#"draggable=true dataTransfer=DataTransfer(type="x-exact/card", data="a", effectAllowed="move")"#,
            true,
        ),
        ("", false),
        (
            r#"draggable=true dataTransfer=DataTransfer(text="Lake")"#,
            true,
        ),
        (
            r#"draggable=true dataTransfer=DataTransfer(files=["assets/z.jpg"], names=["Peak"])"#,
            true,
        ),
        (
            r#"draggable=true dataTransfer=DataTransfer(text="Peak", html=`<p>Peak</p><img src="assets/z.jpg">`, pictures=["assets/z.jpg"])"#,
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    link href=\"/items\" {attr}:\n      text \"Items\"\n"
        ))
        .unwrap();
        check_drag_hooks(&plan, expected, false);
        assert_eq!(
            crate::selection::drag_assets(&plan),
            attr.contains("assets/")
        );
    }
}

#[test]
fn local_drop_requires_a_destination_and_a_source() {
    let source = include_str!("../../tests/gestures/spring-links/app.contract");
    let plan = contract::compile(source).unwrap();
    check_drag_hooks(&plan, true, true);
    let without_offer = contract::compile(
        r#"component App:
  state count = 0
  action add(e: DragEvent):
    count = count + 1
  view:
    view dropAccept="x-exact/landmark" drop=add:
      link href="/detail":
        text `Count ${count}`
"#,
    )
    .unwrap();
    assert!(!crate::selection::local_drops(&without_offer));
    check_drag_hooks(&without_offer, false, false);
    let shelf = contract::compile(
        r#"component App:
  state count = 0
  action receive(e: DragEvent):
    count = e.files.length
  view:
    column dropAccept="x-exact/file" drop=receive:
      text `Count ${count}`
"#,
    )
    .unwrap();
    check_drag_hooks(&shelf, false, true);
    for (extra, expected) in [
        ("", false),
        (r#", type="x-exact/landmark", data="42""#, true),
    ] {
        let observer = contract::compile(&format!(
            r#"component App:
  state count = 0
  action observe(e: DragEvent):
    count = count + 1
  view:
    view dragover=observe:
      link href="/detail" draggable=true dataTransfer=DataTransfer(text="Lake"{extra}):
        text "Lift"
"#
        ))
        .unwrap();
        assert_eq!(crate::selection::local_drops(&observer), expected);
        check_drag_hooks(&observer, true, expected);
    }
}

#[test]
fn spring_link_behavior_is_opt_in() {
    for (attr, expected) in [("", false), ("springload=true", true)] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    link href=\"/items\" {attr}:\n      text \"Items\"\n"
        ))
        .unwrap();
        let hooks = SwiftHooks {
            hrefs: crate::selection::hrefs(&plan),
            spring_links: crate::selection::spring_links(&plan),
            ..Default::default()
        };
        let mut links = String::new();
        hooks.emit(&mut links);
        assert_eq!(
            links.contains("UISpringLoadedInteractionBehavior"),
            expected
        );
    }
}

#[test]
fn reorder_reads_applied_credit_only_with_scroll_padding() {
    let src = r#"component App
  state padded = true
  state cards = ["a", "b"]
  view
    main viewport-fit="cover"
      box height="env(safe-area-inset-top)"
      list id="cards" virtualized=true estimated-item-height=40 height=200 padding-top="env(safe-area-inset-top)"
        for card in cards key=card
          column height=40
            box reorderFor="cards" width=24 height=24
            text card
"#;
    let fixed = src.replace(
        r#"padding-top="env(safe-area-inset-top)""#,
        r#"padding-top="64px""#,
    );
    let dynamic = src.replace(
        r#"padding-top="env(safe-area-inset-top)""#,
        r#"padding-top=(padded ? "env(safe-area-inset-top)" : "64px")"#,
    );
    for (gestures, scroll, viewport, padding, handle, fixture) in [
        (true, true, true, true, true, src),
        (true, true, true, true, false, src),
        (false, true, true, true, false, src),
        (true, false, true, true, true, src),
        (true, true, false, true, true, src),
        (true, true, true, false, true, fixed.as_str()),
        (true, true, true, true, true, dynamic.as_str()),
    ] {
        let mut source = fixture.to_owned();
        if !handle {
            source = source.replace(r#"reorderFor="cards""#, "");
        }
        let plan = contract::compile(&source).unwrap();
        for snap in [false, true] {
            let mut out = String::new();
            SwiftHooks {
                owner: super::super::owner_policy(&plan),
                gestures,
                snap,
                scroll,
                viewport,
                ..Default::default()
            }
            .emit(&mut out);
            let active = scroll && viewport && padding && (snap || (gestures && handle));
            assert_eq!(out.contains("struct SnapAreas {"), snap);
            assert_eq!(out.contains("typealias SnapScrollBase = "), snap);
            assert_eq!(out.contains("func reorderCredit("), gestures || snap);
            assert_eq!(out.contains("scrollInsets.applied["), active);
            assert_eq!(out.contains("let edges: UIEdgeInsets"), active);
            assert_eq!(out.contains("struct ReorderClearance:"), scroll && viewport);
        }
    }
}

#[test]
fn link_files_require_a_possible_read_grant_before_lift() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let entry = root.join("app.contract");
    for (file, allowed) in [
        (r#""app:/tmp/download""#, true),
        (r#""app:/data/mail/a""#, true),
        (r#""app:/data/mailbox/a""#, false),
        ("`app:/data/mail/${name}`", true),
        ("`app:/data/m${name}`", true),
        ("`app:/data/other/${name}`", false),
    ] {
        std::fs::write(&entry, format!(r#"component App:
  state name = "a"
  view:
    link href="/" draggable=true dataTransfer=DataTransfer(files=[{file}], names=["A"], effectAllowed="copy"):
      text "Drag"
"#)).unwrap();
        std::fs::write(
            root.join("app.ts"),
            r#"export const grants = `fs.read app:/data/mail
fs.read app:/database
fs.read app:/tmp`;"#,
        )
        .unwrap();
        let (plan, map) = contract::compile_path_mapped(&entry).unwrap();
        let reads = crate::build::stage_file_reads(root, &plan, &map, None);
        if allowed {
            reads.unwrap();
            if file.contains("app:/tmp/") {
                assert!(!root.join("ExactDragReads.json").exists());
                continue;
            }
            let staged = std::fs::read_to_string(root.join("ExactDragReads.json")).unwrap();
            assert_eq!(staged, r#"["app:/data/mail"]"#);
        } else {
            assert!(reads.unwrap_err().contains("fs.read app:/data"));
        }
    }
}

#[test]
fn rebuilding_without_drag_files_removes_the_read_table() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let entry = root.join("app.contract");
    std::fs::write(
        root.join("app.ts"),
        r#"export const grants = "fs.read app:/data";"#,
    )
    .unwrap();
    for (link, expected) in [
        (
            r#"link href="/" draggable=true dataTransfer=DataTransfer(files=["app:/data/a"], names=["A"]):
      text "Drag""#,
            true,
        ),
        (r#"text "Plain""#, false),
    ] {
        std::fs::write(&entry, format!("component App:\n  view:\n    {link}\n")).unwrap();
        let (plan, map) = contract::compile_path_mapped(&entry).unwrap();
        crate::build::stage_file_reads(root, &plan, &map, None).unwrap();
        assert_eq!(root.join("ExactDragReads.json").exists(), expected);
    }
}

#[test]
fn drag_readers_follow_the_operation_and_end_handler() {
    use crate::build::{
        core_product::{Own, Selected},
        session_archive::SessionArchive,
        BuildAction,
    };
    for (fields, listener, moves, reports) in [
        (r#"text="Peak""#, "", false, false),
        (r#"text="Peak""#, "dragend=finish", false, true),
        (
            r#"type="x-exact/card", data="a", effectAllowed="move""#,
            "",
            true,
            false,
        ),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  state result = ""
  action finish(e: DragEvent):
    result = e.dropEffect
  view:
    link href="/" draggable=true dataTransfer=DataTransfer({fields}) {listener}:
      text result
"#
        ))
        .unwrap();
        let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
        let mut hooks = SwiftHooks::default();
        hooks.select_plan_readers(&plan, &own, false);
        own.config.select_controls(&hooks);
        let session = SessionArchive::for_plan(&plan, false, None).unwrap_or_default();
        let (_, _, args) = session.recipe("out", "aarch64-apple-ios", "rust-native", "shown");
        for flags in [own.config.product_rustflags().join(" "), args.join(" ")] {
            assert_eq!(flags.contains("exact_link_drags"), moves, "{fields}");
            assert_eq!(flags.contains("exact_drag_results"), reports, "{listener}");
        }
    }
}
