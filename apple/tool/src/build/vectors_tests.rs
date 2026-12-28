use super::super::swift_hooks::{window_hooks::attach_effect_hosts, SwiftHooks};

/// Only a drawing that moves links the timings, and `TransformHost` is not part of them.
#[test]
fn a_still_drawing_links_no_motion() {
    let links = |shape: &str, canvas, reloadable| {
        let source = format!("component App:\n  state n = 0\n  view:\n    svg width=9 height=9:\n      circle fill=(n == 0 ? \"red\" : \"blue\") {shape}\n");
        let plan = contract::compile(&source).unwrap();
        let mut hooks = SwiftHooks {
            uses_transform: crate::selection::uses_box_transforms(&plan),
            ..Default::default()
        };
        let mut sources = Default::default();
        attach_effect_hosts(&mut hooks, &plan, canvas, reloadable, &mut sources);
        let has = |name: &str| sources.iter().any(|p| p.ends_with(name));
        assert_eq!(hooks.vector_motion, has("vectors/Timing.swift"), "{shape}");
        assert_eq!(hooks.vector_motion, has("transform/TransitionTiming.swift"));
        assert_eq!(has("transform/TransformHost.swift"), reloadable && !canvas);
        hooks.vector_motion
    };
    for (shape, moves) in [
        ("r=n", false),
        ("r=4 stroke=\"red\" stroke-dasharray=4", false),
        ("r=4 transition=\"r 1s\"", false),
        ("r=n transition=\"none\"", false),
        ("r=4 transition=\"fill 1s\"", true),
        ("r=n transition=\"r 1s\"", true),
        (
            "r=4 stroke=\"red\" stroke-dasharray=4 stroke-dashoffset=n",
            true,
        ),
        ("r=4 stroke=\"red\" stroke-dasharray=n", true),
    ] {
        assert_eq!(links(shape, false, false), moves, "{shape}");
    }
    assert!(
        links("r=4", false, true),
        "a shared host draws other apps too"
    );
    for (shape, reloadable) in [("r=4", true), ("r=n transition=\"r 1s\"", false)] {
        assert!(!links(shape, true, reloadable), "a canvas has no vectors");
    }
}

/// An item that leaves or moves changes only the group around its loop.
#[test]
fn a_loop_in_a_drawing_links_its_code_and_follows_changed_groups() {
    for (shape, loops) in [
        ("circle r=4", false),
        ("for r in [4, 9] key=r:\n        circle r=r", true),
    ] {
        let source = format!("component App:\n  view:\n    svg width=9 height=9:\n      {shape}\n");
        let plan = contract::compile(&source).unwrap();
        let mut hooks = SwiftHooks {
            vectors: true,
            ..Default::default()
        };
        attach_effect_hosts(&mut hooks, &plan, false, false, &mut Default::default());
        assert_eq!(hooks.vector_loops, loops);
        let mut swift = String::new();
        hooks.emit(&mut swift);
        assert_eq!(swift.contains("SceneKind.svgpart"), loops);
    }
}
