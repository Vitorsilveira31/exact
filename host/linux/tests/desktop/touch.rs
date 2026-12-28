//! Gestures in a window: what a release may commit, and which presenter runs it.
use super::{app, boot};
use exact_linux_api::{decode, describe, encode, Provider};

#[test]
fn seeded_swipe_requires_the_motion_runner_and_a_single_program() {
    let source = include_str!("../../trials/gtk/swipe.contract");
    let plan = contract::compile(source).unwrap();
    let root = tempfile::tempdir().unwrap();
    let mut host: exact_linux::Host = exact_linux::Host::boot_product(
        plan.clone(),
        "/",
        (),
        (),
        (480, 450),
        exact_linux_api::desktop_links(),
    )
    .unwrap();
    host.frame().unwrap();
    let node = host.find("item-Amber").unwrap();
    let generation = host.snapshot().item(node).unwrap().node.generation;
    let data = host.companion().nodes[&node].dataset.as_deref().unwrap();
    assert!(exact_linux_api::gesture_spec(data).is_some());
    host.gesture(
        node,
        generation.wrapping_add(1),
        exact_motion::gesture::GestureCommitKind::SwipeLeft,
    )
    .unwrap();
    host.frame().unwrap();
    assert_eq!(host.find("item-Amber"), Some(node));
    host.gesture(
        node,
        generation,
        exact_motion::gesture::GestureCommitKind::SwipeLeft,
    )
    .unwrap();
    host.frame().unwrap();
    assert!(host.find("item-Amber").is_none());
    assert!(host.find("item-Birch").is_some());
    let info = describe(root.path(), &plan, false).unwrap();
    assert_eq!(info.provider(&plan).runner(), "exact-linux-motion");
    let bytes = encode(&info, &plan).unwrap();
    assert!(exact_linux_api::decode_for::<false>(&bytes).is_err());
    assert!(decode(&bytes).is_ok());
    assert_ne!(info.provider(&plan).protocol(), Provider::Plain.protocol());
    let text = contract::compile(
        r#"
component App:
  view:
    text "label" gesture="swipe(left)"
"#,
    )
    .unwrap();
    assert!(describe(root.path(), &text, false).is_err());
    for other in [
        "swipe(left); tap(taps=2); simultaneous(0, 1)",
        "swipe(left); pan; simultaneous(0, 1)",
        "swipe(left, scroll=block)",
    ] {
        let changed = source.replace("swipe(left, knee=56, commit=110, resistance=0.2)", other);
        let plan = contract::compile(&changed).unwrap();
        assert!(describe(root.path(), &plan, false).is_err(), "{other}");
    }
}

#[test]
fn seeded_two_pans_admit_only_what_the_window_does() {
    let admitted = |spec: &str| {
        let data = serde_json::json!({ "exact-gesture": spec }).to_string();
        exact_linux_api::gesture_spec(&data).is_some()
    };
    for beside in ["", "; photo-transform; pinch; tap(taps=2)"] {
        let with = |pans: &str| admitted(&format!("{pans}{beside}"));
        assert!(with("pan(x); pan(y, pointers=1..3)"), "{beside}");
        assert!(with("pan(y, pointers=2); pan(x)"), "{beside}");
        // A third finger ends the gesture.
        assert!(!with("pan(x, pointers=3); pan(y)"), "{beside}");
        assert!(!with("pan(x, scroll=block); pan(y)"), "{beside}");
        assert!(!with("pan(x); pan(y); pan(x)"), "{beside}");
        assert!(!with("pan(x); pan(any)"), "{beside}");
    }
    for other in [
        "pinch(scroll=simultaneous)",
        "tap(taps=2, scroll=simultaneous)",
        "photo-transform(scroll=yield)",
        "tap(taps=1)",
        "pinch; pinch",
        "swipe(left)",
    ] {
        assert!(!admitted(&format!("pan(x); pan(y); {other}")), "{other}");
    }
}

#[test]
fn seeded_sheet_requires_handoff_and_a_mounted_detent_target() {
    let source = include_str!("../../trials/gtk/sheet.contract");
    let plan = contract::compile(source).unwrap();
    let root = tempfile::tempdir().unwrap();
    let app = describe(root.path(), &plan, false).unwrap();
    assert_eq!(app.provider(&plan).runner(), "exact-linux-motion");
    let mut host: exact_linux::Host = exact_linux::Host::boot_product(
        plan.clone(),
        "/",
        (),
        (),
        (540, 520),
        exact_linux_api::desktop_links(),
    )
    .unwrap();
    host.frame().unwrap();
    let read_offset = |host: &exact_linux::Host| {
        host.companion().nodes[&host.find("sheet").unwrap()]
            .translation
            .unwrap_or_default()[1]
    };
    let node = host.find("sheet").unwrap();
    let generation = host.snapshot().item(node).unwrap().node.generation;
    for (target, velocity, expected) in [
        (-60., f64::NAN, 0.),
        (-120., -75.5, -120.),
        (-60., 5., -60.),
    ] {
        let action = exact_motion::gesture::GestureCommitKind::DetentRelease { target, velocity };
        host.gesture(node, generation, action).unwrap();
        host.frame().unwrap();
        assert_eq!(read_offset(&host), expected);
        let speed = if velocity.is_finite() { velocity } else { 0. };
        assert_eq!(
            host.text("speed").unwrap(),
            format!("Release speed: {speed}")
        );
    }
    host.press(host.find("reset").unwrap()).unwrap();
    host.frame().unwrap();
    assert_eq!(read_offset(&host), 0.);
    let no_transfer = contract::compile(&source.replace("handoff", "simultaneous")).unwrap();
    assert!(describe(root.path(), &no_transfer, false).is_err());
}

#[test]
fn seeded_drawer_uses_the_current_height_and_valid_release() {
    use exact_motion::gesture::GestureCommitKind::HeightRelease;
    let source = include_str!("../../trials/gtk/drawer.contract");
    let plan = contract::compile(source).unwrap();
    let root = tempfile::tempdir().unwrap();
    describe(root.path(), &plan, false).unwrap();
    let mut host = boot(plan, (540, 520));
    host.frame().unwrap();
    let node = host.find("drawer").unwrap();
    let generation = host.snapshot().item(node).unwrap().node.generation;
    for (height, velocity, expected, count) in [
        (-20., 10., 64., 0),
        (124., f64::INFINITY, 64., 0),
        (124., 150., 124., 1),
        (64., -50., 64., 2),
    ] {
        host.gesture(node, generation, HeightRelease { height, velocity })
            .unwrap();
        host.frame().unwrap();
        assert_eq!(host.snapshot().item(node).unwrap().node.height, expected);
        assert_eq!(
            host.text("result").unwrap(),
            format!("Height: {expected}, releases: {count}")
        );
        if count > 0 {
            assert_eq!(host.text("speed").unwrap(), format!("Speed: {velocity}"));
        }
    }
    let leak = contract::compile(&source.replace("64 124)", "64 124, scroll=handoff)")).unwrap();
    assert!(describe(root.path(), &leak, false).is_err());
}

#[test]
fn seeded_hold_and_drag_preserves_event_order_and_rejects_a_second_owner() {
    use exact_motion::gesture::GestureCommitKind::*;
    let source = include_str!("../../trials/gtk/hold.contract");
    let root = tempfile::tempdir().unwrap();
    let plan = contract::compile(source).unwrap();
    describe(root.path(), &plan, false).unwrap();
    for changed in [
        "simultaneous(0, 1)",
        "sequence(1, 0)",
        "sequence(0, 1, gap=0.4)",
    ] {
        let altered = contract::compile(&source.replace("sequence(0, 1)", changed)).unwrap();
        assert!(describe(root.path(), &altered, false).is_err());
    }
    let mut host = boot(plan, (540, 520));
    host.frame().unwrap();
    let node = host.find("parcel").unwrap();
    let generation = host.snapshot().item(node).unwrap().node.generation;
    host.gesture(node, generation, LongPress).unwrap();
    host.frame().unwrap();
    assert_eq!(host.text("status").unwrap(), "Holds: 1, drops: 0");
    let release = PanRelease {
        vx: 22.,
        vy: -6.,
        dx: 80.,
        dy: 12.5,
        clause: 1,
    };
    host.gesture(node, generation, release).unwrap();
    host.frame().unwrap();
    assert_eq!(host.text("status").unwrap(), "Holds: 1, drops: 1");
    let moved = "Speed: 28, moved 80, 12.5 by clause 1";
    assert_eq!(host.text("speed").unwrap(), moved);
}

#[test]
fn seeded_photo_has_one_transform_release_and_a_separate_double_tap() {
    use exact_motion::gesture::GestureCommitKind::*;
    let source = include_str!("../../trials/gtk/photo.contract");
    let root = tempfile::tempdir().unwrap();
    let plan = contract::compile(source).unwrap();
    describe(root.path(), &plan, false).unwrap();
    for bad in [
        source.replace("taps=2", "taps=3"),
        source.replace("simultaneous", "exclusive"),
    ] {
        let bad = contract::compile(&bad).unwrap();
        assert!(describe(root.path(), &bad, false).is_err());
    }
    let mut host = boot(plan, (540, 520));
    host.frame().unwrap();
    let node = host.find("card").unwrap();
    let generation = host.snapshot().item(node).unwrap().node.generation;
    for scale in [0., f64::NAN, 1.5] {
        host.gesture(
            node,
            generation,
            TransformRelease {
                x: 21.,
                y: -9.,
                scale,
                vx: 11.,
                vy: 6.,
                vscale: -3.,
            },
        )
        .unwrap();
        host.frame().unwrap();
    }
    assert_eq!(host.companion().nodes[&node].scale, Some(1.5));
    assert_eq!(
        host.text("details").unwrap(),
        "Transform: 21, -9, 1.5, speed: 14"
    );
    assert_eq!(host.text("status").unwrap(), "Releases: 1, resets: 0");
    host.gesture(node, generation, DoubleTap { x: 12., y: 18. })
        .unwrap();
    host.frame().unwrap();
    assert_eq!(host.text("status").unwrap(), "Releases: 1, resets: 1");
    assert_eq!(host.text("point").unwrap(), "Tap: 12, 18");
    assert_eq!(host.companion().nodes[&node].translation, Some([0., 0.]));
}

#[test]
fn seeded_reorder_uses_the_full_list_and_the_destination_generation() {
    use exact_motion::gesture::{GestureCommitKind, ReorderDropCommit};
    let (root, plan) = app("apple-gestures");
    let source = std::fs::read_to_string(root.join("app.contract")).unwrap();
    let conflict = source.replace(r#"touch-action="none""#, r#"touch-action="pan-y""#);
    assert!(describe(&root, &contract::compile(&conflict).unwrap(), false).is_err());
    let product = describe(&root, &plan, false).unwrap();
    assert_eq!(product.provider(&plan), Provider::Motion);
    let mut host = boot(plan, (740, 810));
    host.frame().unwrap();
    host.press(host.find("tab-reorder").unwrap()).unwrap();
    host.frame().unwrap();
    let commit = |host: &mut exact_linux::Host,
                  from: &str,
                  to: &str,
                  key: &str,
                  before: Option<&str>,
                  stale: bool| {
        let node = host.find(to).unwrap();
        let generation = host.snapshot().item(node).unwrap().node.generation;
        let action = GestureCommitKind::ReorderDrop(Box::new(ReorderDropCommit {
            from_list_id: from.into(),
            to_list_id: to.into(),
            item_key: key.into(),
            before_key: before.map(str::to_owned),
        }));
        host.gesture(node, generation + u32::from(stale), action)
            .unwrap();
        host.frame().unwrap();
    };
    let parts = host.reorders();
    use exact_core_engine::ReorderPart::{Handle, List, Row};
    assert!(parts
        .iter()
        .any(|p| matches!(p, List { id, count: 12, .. } if id == "single-list")));
    assert!(parts
        .iter()
        .any(|p| matches!(p, Handle { id, disabled: false, .. } if id == "col-todo")));
    assert!(parts
        .iter()
        .any(|p| matches!(p, Row { key, index: 0, .. } if key == "t1")));
    let list = "single-list";
    let todo = "col-todo";
    let done = "col-done";
    commit(&mut host, list, list, "t1", Some("t2"), false);
    commit(&mut host, list, list, "t1", Some("missing"), false);
    commit(&mut host, list, list, "t1", Some("t4"), true);
    commit(&mut host, list, done, "t1", None, false);
    assert_eq!(host.text("reorder-status").unwrap(), "Drops: 0 · none");
    commit(&mut host, list, list, "t12", Some("t2"), false);
    assert_eq!(
        host.text("single-summary").unwrap(),
        "1. Single List (t1, t12, t2, t3)"
    );
    commit(&mut host, todo, done, "c2", None, false);
    assert_eq!(
        host.text("board-summary").unwrap(),
        "2. Group Board (Todo: c1,c3 | Done: c2)"
    );
    commit(&mut host, todo, done, "c2", None, false);
    assert_eq!(
        host.text("reorder-status").unwrap(),
        "Drops: 2 · c2:col-todo->col-done@end"
    );
    commit(&mut host, done, todo, "c2", Some("c1"), false);
    assert_eq!(
        host.text("board-summary").unwrap(),
        "2. Group Board (Todo: c2,c1,c3 | Done: )"
    );
}
