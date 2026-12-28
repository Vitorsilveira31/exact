//! Select the Android presenters and their wire formats from the compiled plan.
use exact_core_plan::{
    node_bindings,
    paint::{PaintOp, PaintValue},
    presentation,
    vocab::{NodeType, PropId, StyleId},
    BindingKey, Declaration,
};
use exact_plan::{BindingsId, Plan};
use std::{collections::BTreeSet, path::Path};

mod child_order;
pub use child_order::needs_child_order;
use child_order::possible;

/// Whether one fixed text is the whole plan, so the product links the session for that alone.
pub fn is_fixed_text(plan: &Plan) -> bool {
    use exact_plan::input::TEXT_ROOT_TABLES;
    exact_core_plan::plain_text_root(plan)
        && Plan::decode_product::<TEXT_ROOT_TABLES, false>(&plan.encode()).is_ok()
}

pub fn needs_material_backdrop(plan: &Plan) -> bool {
    plan.nodes.iter().any(|node| {
        let bindings = || node_bindings(plan, &node);
        bindings().any(|b| {
            b.is_style(StyleId::GlassTint)
                && possible(plan, &b, |v| {
                    match exact_core_link::parse_style(plan, &b, v) {
                        Some(Declaration::Clear) => false,
                        Some(Declaration::Paint(PaintOp {
                            value: PaintValue::Pair(colors),
                            ..
                        })) => colors.iter().any(|c| (1..255).contains(&(c & 255))),
                        _ => true,
                    }
                })
        }) && bindings().any(|b| {
            b.is_prop(PropId::BackgroundMaterial)
                && possible(plan, &b, |v| {
                    matches!(v.as_str(), Some("glass" | "glass-clear"))
                })
        })
    })
}

/// The scene supplies translation and rotation without a live controller.
pub fn needs_gestures(plan: &Plan) -> bool {
    // A drawing plays the transitions of its shapes.
    let shapes = plan.nodes.iter().filter(|node| {
        NodeType::from_wire(node.node_type)
            .is_some_and(|ty| ty != NodeType::Svg && ty.svg_tag().is_some())
    });
    let drawn: BTreeSet<_> = shapes.flat_map(|node| node.bindings.iter()).collect();
    plan.nodes
        .iter()
        .any(|node| presentation::may_have_gesture(plan, &node))
        || plan
            .handlers
            .iter()
            .any(|h| h.event == exact_plan::EventKind::Reorderdrop)
        || plan.bindings.iter().enumerate().any(|(i, b)| {
            b.is_prop(PropId::ReorderFor)
                || b.is_prop(PropId::ReorderGroup)
                || b.is_prop(PropId::TransformDragFor)
                || b.is_prop(PropId::HeightDragFor)
                || b.is_style(StyleId::Scale)
                || b.is_style(StyleId::Transition) && !drawn.contains(&BindingsId(i as u32))
        })
        || exact_core_link::plan_uses_entry_keyframes(plan)
}

/// An app surface already takes keys on a press. It needs no page action to take text.
pub(crate) fn surface_keyboard(plan: &Plan) -> bool {
    plan.nodes.iter().any(|node| {
        node.surface.is_some()
            && node_bindings(plan, &node).any(|b| {
                b.is_prop(PropId::InputMode)
                    && possible(plan, &b, |v| {
                        v.as_str().is_some_and(|s| s.eq_ignore_ascii_case("text"))
                    })
            })
    })
}

/// Fields and page key handlers can open the keyboard independently of the surface host.
pub fn uses_ime(plan: &Plan) -> bool {
    use exact_core_plan::vocab::NodeType::TextInput;
    use exact_plan::EventKind::{Key, Keyup};
    plan.nodes.iter().any(|n| n.node_type == TextInput as u8)
        || exact_core_plan::canvas_keyboard(plan, &[Key, Keyup])
}

pub fn reads_viewport_scheme(plan: &Plan) -> bool {
    plan.resources.iter().any(|row| {
        plan.str(row.source) == "exactViewport"
            && plan.field_index(row.ty, "prefersColorScheme").is_some()
    })
}

pub fn read_plan(path: &Path) -> crate::Result<Plan> {
    let bytes = std::fs::read(path).map_err(|e| format!("read plan {}: {e}", path.display()))?;
    Plan::decode(&bytes).map_err(|e| format!("decode plan {}: {e}", path.display()))
}

/// The compiled halves of a host pack can come from separate builds.
pub(crate) fn check_scene_wire(
    plan: &Plan,
    dex: &std::collections::HashSet<String>,
    exports: &str,
) -> crate::Result<()> {
    let has = |name: &str| crate::verify::export_names(exports).any(|s| s == name);
    if has("EXACT_CHILD_ORDER") != dex.contains("exact.android.ChildOrder") {
        return Err(
            "Android library and DEX disagree on child order. Rebuild both together.".into(),
        );
    }
    let scheme = reads_viewport_scheme(plan) || has("EXACT_RELOADABLE");
    if scheme != has("Java_exact_android_WindowScheme_setDark")
        || scheme != dex.contains("exact.android.WindowScheme")
        || dex.contains("exact.android.WindowSchemeStubKt")
    {
        return Err(
            "Rebuild the Android library and DEX together for this plan's colour scheme.".into(),
        );
    }
    let glass = needs_material_backdrop(plan);
    if glass != has("EXACT_MATERIAL_BACKDROP")
        || glass != dex.contains("exact.android.MaterialBackdrop")
    {
        return Err("Android plan, library and DEX disagree on the material backdrop. Rebuild the host for this plan.".into());
    }
    let shapes = exact_vector::lower::binds_shapes(plan);
    if shapes != has("EXACT_BOUND_SHAPES") || shapes != dex.contains("exact.android.BoundShapes") {
        return Err("Android plan, library and DEX disagree on bound SVG shapes. Rebuild the host for this plan.".into());
    }
    let dashes = exact_vector::has_live_dashes(plan, exact_vector::Catalogue::Android);
    if dashes != has("EXACT_BOUND_DASHES") || dashes != dex.contains("exact.android.BoundDashes") {
        return Err("Android plan, library and DEX disagree on bound SVG dashes. Rebuild the host for this plan.".into());
    }
    let loops = exact_vector::has_loops(plan, exact_vector::Catalogue::Android);
    if loops != has("EXACT_VECTOR_LOOPS") || loops != dex.contains("exact.android.VectorLoops") {
        return Err("Android plan, library and DEX disagree on loops in an SVG. Rebuild the host for this plan.".into());
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_a_motion_or_gesture_channel_needs_the_controller() {
        for (binding, expected) in [
            ("", false),
            ("opacity=0.5", false),
            (r#"gesture="swipe(both, knee=64, commit=110)""#, true),
            ("scale=0.8", true),
            (r#"rotate="30deg""#, false),
            (r#"translate="0px 10px""#, false),
            (r#"transition="scale 200ms ease""#, true),
            (r#"animation="show 200ms""#, true),
            (r#"animation="none""#, false),
            (r#"-exact-exit-animation="show 200ms""#, false),
        ] {
            let src = format!(
                "keyframes show:\n  from opacity=0\n  to opacity=1\ncomponent App:\n  view:\n    column {binding}:\n      text \"Row\"\n"
            );
            let plan = contract::compile(&src).unwrap();
            assert_eq!(needs_gestures(&plan), expected, "{binding}");
        }
        for (root, expected) in [("", false), (" transition=\"opacity 1s\"", true)] {
            let src = format!(
                "component App:\n  state n = 0\n  view:\n    svg width=9 height=9 stroke=\"red\"{root}:\n      circle r=4 stroke-dasharray=9 stroke-dashoffset=n transition=\"stroke-dashoffset 1s\"\n"
            );
            let plan = contract::compile(&src).unwrap();
            assert_eq!(needs_gestures(&plan), expected, "{root}");
        }
    }

    #[test]
    fn a_surface_can_ask_for_text_without_a_page_key_handler() {
        for (mode, expected) in [
            ("", false),
            ("inputmode=\"none\"", false),
            ("inputmode=\"text\"", true),
            ("inputmode=(typing ? \"text\" : \"none\")", true),
        ] {
            let src = format!(
                "component App:\n  state typing = false\n  view:\n    canvas surface=terminal() {mode} aria-label=\"Terminal\"\n"
            );
            let plan = contract::compile(&src).unwrap();
            assert_eq!(surface_keyboard(&plan), expected, "{mode}");
            // The same plan can name a world. Its canvas alone must not select keyboard motion.
            assert!(!uses_ime(&plan), "{mode}");
        }
    }

    #[test]
    fn a_canvas_that_hears_only_a_release_can_open_the_keyboard() {
        for (heard, expected) in [
            ("keydown=hear", true),
            ("keyup=hear", true),
            ("focus=seen", false),
        ] {
            let src = format!(
                "component App:\n  state last = \"\"\n  action hear(key: string):\n    last = key\n  action seen:\n    last = \"\"\n  view:\n    canvas tabindex=0 inputmode=\"text\" {heard} aria-label=\"Terminal\"\n"
            );
            assert_eq!(
                uses_ime(&contract::compile(&src).unwrap()),
                expected,
                "{heard}"
            );
        }
    }

    #[test]
    fn only_ranks_on_mounted_children_select_two_orders() {
        let cases = [
            ("column opacity=0.9", "button \"Count\"", false),
            ("column", "view position=\"static\" opacity=1", false),
            ("column", "view position=\"absolute\"", true),
            ("column", "view position=\"relative\"", true),
            ("view display=\"block\"", "view z-index=2", false),
            ("column", "view z-index=2", true),
            ("column", "view z-index=\"auto\"", false),
            ("column", "view opacity=0.9", true),
            ("column", r#"view popover="auto" position="relative""#, true),
            ("column", r#"view popover="auto" position="absolute""#, true),
            (
                "column",
                r#"view popover="auto" position="sticky" top=0"#,
                true,
            ),
            (
                "column",
                r#"view popover="auto" position=(raised ? "relative" : "static")"#,
                true,
            ),
            ("column", r#"view popover="auto" position="static""#, false),
            (
                "column",
                r#"view popover="auto" position=(raised ? "static" : "static")"#,
                true,
            ),
            ("column", r#"view popover="auto" opacity=0.9"#, false),
            ("column", r#"view popover="auto" z-index=3"#, false),
            ("column", r#"view popover="auto" rotate="0deg""#, false),
            (
                "column",
                r##"image "assets/photo.png" popover="auto" -exact-tint-color="#ff0000""##,
                true,
            ),
            (
                "column",
                r#"view popover=(raised ? some("auto") : none) z-index=3"#,
                true,
            ),
            ("column", "view opacity=(raised ? 1 : 0.9)", true),
            ("column", "button \"OK\" buttonStyle=\"filled\"", false),
            (
                "column",
                "button \"OK\" buttonStyle=\"filled\" disabled=true",
                true,
            ),
            ("column", "view order=(raised ? 1 : 0)", true),
            ("column", "view order=0", false),
            ("view", "view order=1", false),
            ("column", "view scale=1", true),
            ("column", "view rotate=\"0deg\"", true),
            ("column", "image \"symbol:star\"", true),
            ("column", "image \"assets/photo.png\"", false),
        ];
        for (root, child, selected) in cases {
            let src = format!(
                "component App:\n  state raised = true\n  view:\n    {root}:\n      {child}\n      text \"Next\"\n"
            );
            let plan = contract::compile(&src).unwrap();
            assert_eq!(needs_child_order(&plan), selected, "{root} / {child}");
        }
    }

    #[test]
    fn a_mounted_component_can_supply_a_positioned_child() {
        let plan = contract::compile(
            r#"component App:
  view:
    column:
      Badge()
      text "Next"

component Badge:
  view:
    view position="absolute"
"#,
        )
        .unwrap();
        assert!(needs_child_order(&plan));
    }
}
