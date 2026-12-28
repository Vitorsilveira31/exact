use exact_core_link::{admit, boot};
use exact_plan::{ActionsId, Plan, SlotsId, Value};

fn uikit_with_controls(plan: &Plan) -> exact_core_plan::Admission {
    let mut links = exact_core_link::DYNAMIC;
    links.property_mask |= exact_core_plan::CONTROLS;
    links
        .admit_on(exact_core_plan::AdmissionHost::UIKit, plan, |_, _| {})
        .unwrap()
}

#[test]
fn uikit_rotation_needs_a_presenter_even_with_controls() {
    use exact_core_plan::{AdmissionHost, StyleColumn, CONTROLS};
    let plan = contract::compile("component App:\n  view:\n    view rotate=\"45deg\"\n").unwrap();
    let mut links = exact_core_link::dynamic(StyleColumn::Web);
    links.property_mask |= CONTROLS;
    let report = links
        .admit_on(AdmissionHost::Portable, &plan, |_, _| {})
        .unwrap();
    for key in ["style.rotate", "style.rotate_axis"] {
        assert_eq!(report.missing.get(key), Some(&1), "{key}");
    }
    if AdmissionHost::CURRENT == AdmissionHost::Portable {
        let err = exact_core_link::boot_at_with_facts(
            &plan,
            1,
            Default::default(),
            "/",
            0.,
            StyleColumn::Web,
            None,
        )
        .err();
        assert!(err.is_some_and(|s| s.contains("style.rotate_axis")));
    }
}

#[test]
fn appkit_and_android_rotation_keep_their_planar_boundaries() {
    use exact_core_plan::{AdmissionHost, StyleColumn, CONTROLS};
    use AdmissionHost::{AndroidCanvas, AppKit};
    fn check(plan: &Plan, node: &str, mac: bool, canvas: bool) {
        for (name, host, valid) in [("AppKit", AppKit, mac), ("Android", AndroidCanvas, canvas)] {
            for controls in [0, CONTROLS] {
                let mut links = exact_core_link::dynamic(StyleColumn::Web);
                links.property_mask |= controls;
                let report = links.admit_on(host, plan, |_, _| {}).unwrap();
                assert_eq!(
                    report.missing.is_empty(),
                    valid,
                    "{name} {controls} {node} {:?}",
                    report.missing
                );
                for key in ["value.style.rotate", "value.style.rotate_axis"] {
                    assert_eq!(
                        report.missing.contains_key(key),
                        !valid,
                        "{name} {controls} {key} {node}"
                    );
                }
            }
        }
        for scene in [false, true] {
            let product = exact_core_link::emit_appkit(plan, false, false, true, scene);
            assert_eq!(product.is_ok(), mac, "{node} {product:?}");
            if let Ok(product) = product {
                assert!(product.contains(".with_rotation::<false, false>()"));
                let op = if node.contains("none") {
                    "clear_rotation"
                } else {
                    "rotation"
                };
                assert_eq!(
                    product.matches(&format!("PaintOp::{op}(")).count(),
                    1,
                    "{node}"
                );
            }
        }
        assert!(exact_core_link::emit_appkit(plan, false, false, false, false).is_err());
        if AdmissionHost::CURRENT.presenter() == AndroidCanvas && cfg!(exact_native) {
            let emitted = exact_core_link::emit(plan);
            assert_eq!(emitted.is_ok(), canvas, "{node} {emitted:?}");
            assert!(exact_core_link::emit_terminal(plan).is_err());
        }
    }
    let compile = |node: &str| {
        let source = format!("component App:\n  state on = false\n  view:\n    {node}\n");
        contract::compile(&source).unwrap()
    };
    let full_turn = "column rotate=\"1turn\":\n      text \"Child\"";
    for (node, mac, canvas) in [
        (r#"view rotate="45deg""#, true, true),
        (r#"text "Turn" rotate="0 0 -1 90deg""#, true, true),
        (r#"view rotate="none""#, true, true),
        (r#"view rotate="x 45deg""#, false, false),
        (r#"view rotate="y 45deg""#, false, false),
        (r#"view rotate=(on ? "x 45deg" : "none")"#, false, false),
        (full_turn, true, true),
        ("column rotate=\"30deg\":\n      text \"Child\"", true, true),
        (
            "column rotate=\"30deg\":\n      input aria-label=\"Name\"",
            true,
            false,
        ),
        (r#"input aria-label="Name" rotate="30deg""#, true, false),
    ] {
        let plan = compile(node);
        exact_core_link::admit_ios(&plan, false).unwrap();
        check(&plan, node, mac, canvas);
    }

    let mut builder = exact_plan::builder::PlanBuilder::from_plan(compile(full_turn));
    builder.theme_token("1turn", "", "30", 2, &[]);
    let plan = Plan::decode(&builder.finish().unwrap().encode()).unwrap();
    refuse_rotation(&plan);
    check(&plan, "theme collision", false, false);
}

#[test]
fn uikit_rotation_cannot_take_a_scale_pivot_through_controls() {
    for (extra, valid) in [("", true), (r#" rotate="45deg""#, false)] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    view transform-origin=\"left\" scale=2{extra}\n"
        ))
        .unwrap();
        let report = uikit_with_controls(&plan);
        assert_eq!(report.missing.is_empty(), valid, "{extra}");
        assert_eq!(
            report.missing.contains_key("value.style.transform_origin"),
            !valid
        );
    }
}

#[test]
fn uikit_rotation_keeps_the_angle_and_axis_together() {
    use exact_plan::{builder::PlanBuilder, BindingKind};
    use exact_schema::StyleId::{Opacity, Rotate, RotateAxis};
    let p =
        contract::compile("component App:\n  view:\n    view rotate=\"0 0 -1 30deg\"\n").unwrap();
    exact_core_link::admit_ios(&p, false).unwrap();
    for (original, replacement, value) in [
        (Rotate, Opacity, Value::Number(1.)),
        (RotateAxis, Opacity, Value::Number(1.)),
        (RotateAxis, RotateAxis, Value::str("30deg")),
    ] {
        let mut builder = PlanBuilder::from_plan(p.clone());
        let expr = builder.constant(&value);
        let mut plan = builder.finish().unwrap();
        let row = plan
            .bindings
            .to_mut()
            .iter_mut()
            .find(|b| b.kind == BindingKind::Style && b.id == original as u16)
            .unwrap();
        row.id = replacement as u16;
        row.expr = expr;
        let wire = Plan::decode(&plan.encode()).unwrap();
        assert!(exact_core_link::admit_ios(&wire, false).is_err());
        assert!(exact_core_link::emit_appkit(&wire, false, false, true, false).is_err());
        let canvas = exact_core_link::DYNAMIC
            .admit_on(
                exact_core_plan::AdmissionHost::AndroidCanvas,
                &wire,
                |_, _| {},
            )
            .unwrap();
        assert!(canvas
            .missing
            .keys()
            .any(|k| k.starts_with("value.style.rotate")));
        let report = uikit_with_controls(&wire);
        assert!(report
            .missing
            .keys()
            .any(|k| k.starts_with("value.style.rotate")));
        for native in [false, true] {
            assert!(exact_core_link::emit_uikit(&wire, false, false, native, false).is_err());
        }
    }
}

#[test]
fn uikit_rotation_pairs_repeated_declarations_in_order() {
    use exact_schema::StyleId::{Rotate, RotateAxis};
    let p = contract::compile("component App:\n  view:\n    view rotate=\"x 45deg\"\n").unwrap();
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(p);
    let expr = builder.constant(&Value::str("-30deg"));
    let mut plan = builder.finish().unwrap();
    let field = |style| {
        plan.bindings
            .iter()
            .find(|b| b.kind == exact_plan::BindingKind::Style && b.id == style as u16)
            .unwrap()
    };
    let (angle, axis) = (field(Rotate), field(RotateAxis));
    let (mut second, mut other) = (angle, axis);
    second.expr = expr;
    other.expr = expr;
    let start = plan.bindings.len() as u32;
    plan.nodes.to_mut()[0].bindings = exact_plan::BindingsRange { start, len: 4 };
    plan.bindings.to_mut().extend([angle, other, second, axis]);
    let wire = Plan::decode(&plan.encode()).unwrap();
    assert!(exact_core_link::admit_ios(&wire, false).is_err());
    let start = start as usize;
    plan.bindings.to_mut().swap(start + 1, start + 3);
    let wire = Plan::decode(&plan.encode()).unwrap();
    exact_core_link::admit_ios(&wire, false).unwrap();
}

#[test]
fn uikit_rotation_reserves_one_choice_per_node() {
    let first = r#"(a ? "45deg" : "0deg")"#;
    let last = r#"(b ? "90deg" : "180deg")"#;
    for region in ["", "for i in [1] key=i:\n        "] {
        for (earlier, later) in [(first, last), (first, r#""90deg""#), (r#""0deg""#, last)] {
            let mut plan = contract::compile(&format!(
                r#"component App:
  state a = false
  state b = false
  view:
    column:
      view rotate={earlier}
      {region}view rotate={later}
"#,
            ))
            .unwrap();
            let [left, right] = [1, 2].map(|i| plan.node(exact_plan::NodesId(i)).bindings);
            assert_eq!(left.start + left.len, right.start);
            plan.nodes.to_mut()[2].bindings = exact_plan::BindingsRange {
                start: left.start,
                len: left.len + right.len,
            };
            refuse_rotation(&plan);
        }
    }
}

const PHOTO: &str = r#"component Photo:
  state size = 0
  action geometry(w: number, h: number, pw: number, ph: number):
    size = w
  action release(dx: number, dy: number, scale: number, vx: number, vy: number, vs: number):
    size = scale
  view:
    column overflow="hidden":
      column id="photo" width="100%" height="100%" box-sizing="border-box":
        column transformDragFor="photo" transformgeometry=geometry transformrelease=release
        text "Caption"
"#;

#[test]
fn uikit_rotation_keeps_a_named_photo_drag_path_unrotated() {
    use exact_core_plan::{AdmissionHost, AdmissionSite};
    let source = PHOTO.replace("component Photo:", "component App:");
    for (site, attr, angle, allowed) in [
        (1, r#"id="photo""#, "x 0deg", true),
        (3, r#""Caption""#, "30deg", true),
        (1, r#"id="photo""#, "30deg", false),
        (1, r#"id="photo""#, "y 60deg", false),
        (0, r#"overflow="hidden""#, "30deg", false),
        (2, r#"transformDragFor="photo""#, "30deg", false),
    ] {
        let choice = format!(r#"rotate=(size > 0 ? "{angle}" : "none")"#);
        let src = source.replace(attr, &format!("{attr} {choice}"));
        let plan = Plan::decode(&contract::compile(&src).unwrap().encode()).unwrap();
        let mut sites = Vec::new();
        let admission = exact_core_link::DYNAMIC
            .admit_on(AdmissionHost::UIKit, &plan, |location, key| {
                if let AdmissionSite::NodeBinding(node, _) = location {
                    if key == "value.style.rotate" {
                        sites.push(node.0);
                    }
                }
            })
            .unwrap();
        let generated = exact_core_link::emit_uikit(&plan, false, false, true, false);
        assert_eq!(
            (admission.missing.is_empty(), generated.is_ok()),
            (allowed, allowed),
            "{attr} {angle} {:?} {:?}",
            admission.missing,
            generated.err()
        );
        assert_eq!(sites, if allowed { vec![] } else { vec![site] });
    }
}

fn check_photo_mounts(p: &Plan, allowed: bool) {
    let issues: Vec<_> = exact_core_plan::presentation::invalid_handles(p).collect();
    let dynamic = exact_core_link::admit_ios(p, false);
    let generated = exact_core_link::emit_uikit(p, false, false, true, false);
    assert_eq!(
        (issues.is_empty(), dynamic.is_ok(), generated.is_ok()),
        (allowed, allowed, allowed),
        "{issues:?} {:?} {:?}",
        dynamic.err(),
        generated.err()
    );
    assert_eq!(
        uikit_with_controls(p)
            .missing
            .contains_key("value.style.rotate"),
        !allowed
    );
}

#[test]
fn uikit_photo_drag_checks_the_winning_literal_rotation() {
    for (first, last, allowed) in [
        ("30deg", "none", true),
        ("x 30deg", "0deg", true),
        ("none", "30deg", false),
    ] {
        let source = PHOTO
            .replace("component Photo:", "component App:")
            .replace(r#"id="photo""#, &format!(r#"id="photo" rotate="{first}""#))
            .replace(r#""Caption""#, &format!(r#""Caption" rotate="{last}""#));
        let mut p = contract::compile(&source).unwrap();
        let target = p
            .node(exact_plan::NodesId(1))
            .bindings
            .iter()
            .map(|id| p.binding(id));
        let pair = p
            .node(exact_plan::NodesId(3))
            .bindings
            .iter()
            .map(|id| p.binding(id))
            .filter(exact_core_plan::presentation::rotates);
        let rows: Vec<_> = target.chain(pair).collect();
        p.nodes.to_mut()[1].bindings = exact_plan::BindingsRange {
            start: p.bindings.len() as u32,
            len: rows.len() as u32,
        };
        p.bindings.to_mut().extend(rows);
        check_photo_mounts(&Plan::decode(&p.encode()).unwrap(), allowed);
    }
}

#[test]
fn uikit_rotation_checks_every_mount_of_a_photo() {
    for angle in ["0deg", "30deg"] {
        let source = format!(
            r#"component App:
  state turned = false
  view:
    column:
      Photo()
      column rotate=(turned ? "{angle}" : "none"):
        Photo()
{PHOTO}"#
        );
        let p = contract::compile_at_tier(&source, contract::ComponentTier::Frames).unwrap();
        assert_eq!(p.component_uses.len(), 2);
        let p = Plan::decode(&p.encode()).unwrap();
        check_photo_mounts(&p, angle == "0deg");
    }
}

#[test]
fn uikit_rotation_checks_only_the_outlets_that_mount_a_photo() {
    for (second, outlet, allowed) in [
        (r#"text "Sibling""#, "0deg", true),
        ("Photo()", "0deg", false),
        (r#"text "Sibling""#, "x 30deg", false),
    ] {
        let source = format!(
            r#"component App:
  state turned = false
  view:
    column:
      Photo()
      Panel():
        Photo()
      column rotate=(turned ? "30deg" : "none"):
        Frame():
          text "Outside"
        Panel():
          {second}
component Panel:
  slot
  view:
    column:
      Frame():
        children
component Frame:
  slot
  state tilted = false
  view:
    column rotate=(tilted ? "{outlet}" : "none"):
      children
{PHOTO}"#
        );
        let p = contract::compile_at_tier(&source, contract::ComponentTier::Frames).unwrap();
        let p = Plan::decode(&p.encode()).unwrap();
        assert_eq!(p.component_slots.len(), 2);
        assert_eq!(
            p.component_use_frames
                .iter()
                .filter(|f| f.slot_arm.is_some())
                .count(),
            4
        );
        check_photo_mounts(&p, allowed);
        if allowed {
            let mut p = p;
            let mut panels = p
                .component_use_frames
                .iter()
                .filter(|f| p.str(p.component_def(p.component_use(f.use_id).def).name) == "Panel");
            let mut shadowed = panels.next().unwrap().clone();
            shadowed.use_id = panels.next().unwrap().use_id;
            p.component_use_frames.push(shadowed);
            check_photo_mounts(&Plan::decode(&p.encode()).unwrap(), true);
        }
    }
}

#[test]
fn uikit_rotation_checks_gesture_ownership_on_decoded_datasets() {
    use exact_plan::{builder::PlanBuilder, BindingKind};
    let source = r#"component App:
  state turned = false
  state raw = "payload"
  view:
    view gesture="pan" rotate=(turned ? "x 40deg" : "-30deg")
"#;
    let label = source.replace(
        r#"gesture="pan""#,
        r#"data-a=(turned ? "exact-gesture" : raw)"#,
    );
    let label = contract::compile(&label).unwrap();
    exact_core_link::emit_uikit(&label, false, false, true, true).unwrap();
    let p = contract::compile(source).unwrap();
    assert!(exact_core_link::admit_ios(&p, false).is_err());
    let mut builder = PlanBuilder::from_plan(p);
    let gesture = builder.constant(&Value::str(r#"{"exact-gesture":"pan"}"#));
    let unicode = builder.constant(&Value::str(r#"{ "exact\u002dgesture" : "pan" }"#));
    let nested = builder.constant(&Value::str(r#"{"outer":{"exact-gesture":"pan"}}"#));
    let quoted = builder.constant(&Value::str(r#"{"a\"exact-gesture":"pan"}"#));
    let data = builder.constant(&Value::str(r#"{"label":"pan"}"#));
    let mut asm = exact_plan::asm::Asm::new();
    asm.load_slot(SlotsId(1));
    let opaque = builder.code(asm);
    let mut asm = exact_plan::asm::Asm::new();
    let (otherwise, join) = (asm.label(), asm.label());
    asm.load_slot(SlotsId(0))
        .jump_if_false(otherwise)
        .str(builder.str("label"))
        .jump(join)
        .place(otherwise)
        .str(builder.str("exact-gesture"))
        .place(join)
        .str(builder.str("pan"))
        .native_props(1);
    let conditional = builder.code(asm);
    let p = builder.finish().unwrap();
    for (name, expr, allowed) in [
        ("ordinary", data, true),
        ("quoted key", quoted, true),
        ("nested key", nested, true),
        ("conditional key", conditional, false),
        ("open", opaque, false),
        ("serialized", gesture, false),
        ("unicode", unicode, false),
    ] {
        let mut q = p.clone();
        q.bindings
            .to_mut()
            .iter_mut()
            .find(|b| b.kind == BindingKind::Prop && b.id == exact_schema::PropId::Dataset as u16)
            .unwrap()
            .expr = expr;
        let q = Plan::decode(&q.encode()).unwrap();
        assert_eq!(
            exact_core_plan::presentation::has_gesture(&q, &q.node(exact_plan::NodesId(0))),
            matches!(name, "serialized" | "unicode"),
            "{name}"
        );
        let ios = exact_core_link::admit_ios(&q, false);
        let generated = exact_core_link::emit_uikit(&q, false, false, true, true);
        assert_eq!(
            (ios.is_ok(), generated.is_ok()),
            (allowed, allowed),
            "{name}"
        );
    }
}

#[test]
fn uikit_rotation_requires_all_dataset_keys_to_be_known() {
    let plan = contract::compile(
        "component App:\n  state key = \"label\"\n  view:\n    view gesture=\"pan\" rotate=\"30deg\"\n"
    ).unwrap();
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(plan);
    let mut props = exact_plan::asm::Asm::new();
    props
        .str(builder.str("exact-gesture"))
        .str(builder.str("pan"))
        .load_slot(SlotsId(0))
        .str(builder.str("tap"))
        .native_props(2);
    let expr = builder.code(props);
    let mut plan = builder.finish().unwrap();
    plan.bindings
        .to_mut()
        .iter_mut()
        .find(|b| {
            b.kind == exact_plan::BindingKind::Prop && b.id == exact_schema::PropId::Dataset as u16
        })
        .unwrap()
        .expr = expr;
    refuse_rotation(&plan);
}

#[test]
fn uikit_rotation_reads_the_last_top_level_gesture_string() {
    use exact_core_plan::presentation::gesture_spec;
    let text = r#"{"exact-gesture":"pan","exact-gesture":"a\"b\u002fc"}"#;
    assert_eq!(gesture_spec(text).as_deref(), Some("a\"b/c"));
    for dataset in [
        r#"{"exact-gesture":"pan","exact-gesture":null}"#,
        r#"{"label":"\"exact-gesture\":\"pan\""}"#,
        r#"{"exact-gesture":"pan"}junk"#,
    ] {
        assert_eq!(gesture_spec(dataset), None, "{dataset}");
    }
}

fn refuse_rotation(plan: &Plan) {
    let wire = Plan::decode(&plan.encode()).unwrap();
    assert!(exact_core_link::admit_ios(&wire, false).is_err());
    assert!(exact_core_link::emit_uikit(&wire, false, false, true, false).is_err());
    let report = uikit_with_controls(&wire);
    assert!(report.missing.contains_key("value.style.rotate"));
}

const LITERAL_ROTATION: exact_core_plan::Links = exact_core_plan::Links {
    styles: Some(&exact_core_plan::StyleUnit {
        paint: Some(const { &exact_core_plan::paint::BOUND.with_rotation::<false, false>() }),
        ..*exact_core_link::DYNAMIC.styles.unwrap()
    }),
    ..exact_core_link::DYNAMIC
};

#[test]
fn uikit_links_the_photo_path_check_only_for_photo_handles() {
    let source = PHOTO
        .replace("component Photo:", "component App:")
        .replace(r#""Caption""#, r#""Caption" rotate="30deg""#);
    let p = contract::compile(&source).unwrap();
    let product = exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
    let missing = LITERAL_ROTATION
        .admit_on(exact_core_plan::AdmissionHost::UIKit, &p, |_, _| {})
        .unwrap()
        .missing;
    assert_eq!(missing.get("style.value-unlinked"), Some(&1));
    assert!(product.contains(".with_rotation::<false, true>()"));
}

#[test]
fn uikit_paint_checks_only_the_transforms_in_the_product() {
    use exact_core_link::DYNAMIC;
    use exact_core_plan::{paint, AdmissionHost, Links, StyleUnit};
    const WITHOUT_TRANSFORMS: Links = Links {
        styles: Some(&StyleUnit {
            paint: Some(&paint::BOUND),
            ..*DYNAMIC.styles.unwrap()
        }),
        ..DYNAMIC
    };
    for (style, rotation, origin, refusal) in [
        ("", None, false, None),
        (r#"rotate="90deg""#, Some(false), false, Some("rotate")),
        (
            r#"rotate=(on ? "none" : "y 30deg")"#,
            Some(true),
            false,
            Some("rotate"),
        ),
        (
            r#"transform-origin="left""#,
            None,
            true,
            Some("transform_origin"),
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state on = false\n  view:\n    view opacity=(on ? 1 : 0.5) scale=2 {style}\n"
        ))
        .unwrap();
        let product = exact_core_link::emit_uikit(&plan, false, false, true, true).unwrap();
        let missing = WITHOUT_TRANSFORMS
            .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
            .unwrap()
            .missing;
        if let Some(key) = refusal {
            assert!(
                missing.contains_key(&format!("value.style.{key}")),
                "{style} {missing:?}"
            );
        } else {
            assert!(missing.is_empty(), "{missing:?}");
        }
        if let Some(choices) = rotation {
            let report = LITERAL_ROTATION
                .admit_on(AdmissionHost::UIKit, &plan, |_, _| {})
                .unwrap();
            assert_eq!(report.missing.contains_key("value.style.rotate"), choices);
        }
        for choices in [false, true] {
            assert_eq!(
                product.contains(&format!(".with_rotation::<{choices}, false>()")),
                rotation == Some(choices),
                "{style}"
            );
        }
        assert_eq!(product.contains(".with_scale_origin()"), origin, "{style}");
    }
}

#[test]
fn uikit_rotation_requires_paint_order_for_active_choices() {
    use exact_core_plan::{AdmissionHost, PAINT_ORDER};
    let p = contract::compile(
        r#"component App:
  state idle = true
  view:
    column:
      text "A" rotate=(idle ? "none" : "0deg")
      text "B"
"#,
    )
    .unwrap();
    let mut links = exact_core_link::DYNAMIC;
    let report = links.admit_on(AdmissionHost::UIKit, &p, |_, _| {}).unwrap();
    assert!(report.missing.is_empty(), "{:?}", report.missing);
    assert!(exact_core_plan::needs_paint_order(&report.used));
    links.property_mask &= !PAINT_ORDER;
    let report = links.admit_on(AdmissionHost::UIKit, &p, |_, _| {}).unwrap();
    assert!(report
        .missing
        .contains_key("layout.positioned-paint-order-unlinked"));
    let product = exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
    assert!(product.contains("PaintOp::clear_rotation()"));
    assert!(product.contains("PaintOp::rotation("));
}

#[test]
fn uikit_keeps_string_rotations_closed() {
    use exact_core_plan::AdmissionHost;
    let plan = |rotation: &str| {
        let source = format!(
            r#"component App:
  state turned = false
  state angle = "45deg"
  state saved = "30deg"
  derive alias = saved
  action edit(input: string):
    angle = input
  view:
    text "Arrow" rotate={rotation}
"#
        );
        Plan::decode(&contract::compile(&source).unwrap().encode()).unwrap()
    };
    let tilt = plan(r#"(turned ? "-5deg" : "5deg") transition="rotate 250ms linear""#);
    exact_core_link::admit_ios(&tilt, false).unwrap();
    let spatial = plan(r#"(turned ? "x 5deg" : "5deg") transition="rotate 250ms linear""#);
    assert!(exact_core_link::admit_ios(&spatial, false).is_err());
    let p = plan(r#"(turned ? "0.25turn 1 2 3" : "-45deg")"#);
    exact_core_link::admit_ios(&p, false).unwrap();
    assert!(uikit_with_controls(&p).missing.is_empty());
    let product = exact_core_link::emit_uikit(&p, false, false, true, true).unwrap();
    assert!(product.contains("exact_core_plan::paint::BOUND"));
    assert_eq!(product.matches("PaintOp::rotat").count(), 2);
    for (axis, angle) in [([1_f32, 2., 3.], 90_f32), ([0., 0., 1.], -45.)] {
        let bits = axis.map(f32::to_bits);
        assert!(product.contains(&format!("PaintOp::rotation({bits:?}, {})", angle.to_bits())));
    }
    let numeric = plan("(turned ? -22.5 : 45)");
    let product = exact_core_link::emit_uikit(&numeric, false, false, true, false).unwrap();
    for angle in [-22.5_f64, 45.] {
        let guard = format!("n.to_bits() == {}", angle.to_bits());
        let arm = format!(
            "PaintOp::rotation([0, 0, {}], {})",
            1_f32.to_bits(),
            (angle as f32).to_bits()
        );
        assert!(product
            .lines()
            .any(|line| line.contains(&guard) && line.contains(&arm)));
    }
    assert!(exact_core_link::emit_uikit(&p, false, false, false, false)
        .unwrap_err()
        .contains("native UIKit transform presenter"));
    for host in [AdmissionHost::Portable, AdmissionHost::AppKit] {
        let mut links = exact_core_link::DYNAMIC;
        for flags in [0, exact_core_plan::CONTROLS] {
            links.property_mask |= flags;
            let admission = links.admit_on(host, &p, |_, _| {}).unwrap();
            let keys = if host == AdmissionHost::AppKit {
                ["value.style.rotate", "value.style.rotate_axis"]
            } else {
                ["style.rotate", "style.rotate_axis"]
            };
            for key in keys {
                assert_eq!(admission.missing.get(key), Some(&1), "{key} {flags}");
            }
        }
    }
    // Contract checks literal arms before encoding. The loader also checks the inactive arm.
    let axis = p
        .strings
        .iter()
        .position(|s| s == "0.25turn 1 2 3")
        .unwrap();
    let malformed = |word: &str| {
        let mut invalid = p.clone();
        invalid.strings.set(axis, word);
        Plan::decode(&invalid.encode()).unwrap()
    };
    let mut themed = exact_plan::builder::PlanBuilder::from_plan(p.clone());
    themed.theme_token("-45deg", "", "30", 2, &[]);
    for (expression, p) in [
        ("open", plan("angle")),
        ("slot", plan("saved")),
        ("slot alias", plan("alias")),
        ("zero axis", malformed("0 0 0 45deg")),
        ("overflow", malformed("1e38turn")),
        ("theme collision", themed.finish().unwrap()),
    ] {
        let mut refused = Vec::new();
        let admission = exact_core_link::DYNAMIC
            .admit_on(AdmissionHost::UIKit, &p, |site, key| {
                if key.starts_with("value.style.rotate") {
                    refused.push(site.binding(&p).unwrap().id);
                }
            })
            .unwrap();
        assert!(!admission.missing.is_empty(), "{expression}");
        for style in [
            exact_schema::StyleId::Rotate,
            exact_schema::StyleId::RotateAxis,
        ] {
            assert!(
                refused.contains(&(style as u16)),
                "{expression} {refused:?}"
            );
        }
        assert!(exact_core_link::emit_uikit(&p, false, false, true, true).is_err());
    }
}

#[test]
#[cfg(target_pointer_width = "64")]
fn uikit_rotation_fits_the_paint_declaration_budget() {
    use exact_core_plan::{paint::PaintOp, Declaration};
    use std::mem::size_of;
    // Every closed paint alternative pays for the largest value, even on an unrotated box.
    let sizes = [size_of::<PaintOp>(), size_of::<Declaration>()];
    assert!(sizes.iter().all(|&n| n <= 40), "{sizes:?}");
}

#[cfg(all(exact_native, not(exact_host_appkit)))]
#[test]
fn uikit_rotation_preserves_each_painted_side_and_corner() {
    let plan = contract::compile(concat!(
        "component App:\n  state on = true\n  action toggle:\n    on = !on\n  view:\n",
        r#"    view width=100 height=60 border-width=1 border-style="solid" "#,
        r##"border-top-color="#102030" border-right-color="#203040" "##,
        r##"border-bottom-color="#304050" border-left-color="#405060" "##,
        "border-top-left-radius=2 border-top-right-radius=3 ",
        "border-bottom-right-radius=4 border-bottom-left-radius=5 ",
        r#"rotate=(on ? "y 60deg" : "none")"#,
        "\n",
    ))
    .unwrap();
    let mut session = boot(
        plan,
        1,
        Default::default(),
        exact_core_plan::StyleColumn::Ios,
    )
    .unwrap();
    let tilted = ([0., 1., 0.], 60.);
    for (i, expected) in [tilted, ([0., 0., 1.], 0.), tilted].into_iter().enumerate() {
        if i != 0 {
            session.action(ActionsId(0), &[]).unwrap();
        }
        let row = session.reader().node_at(0).unwrap();
        let reader = session.style_reader();
        let paint = reader.paint(0, &row, [100., 60.]).unwrap();
        assert_eq!(
            paint.borders,
            [0x102030ff, 0x203040ff, 0x304050ff, 0x405060ff].map(|c| Some([c; 2]))
        );
        assert_eq!(paint.corners, [2., 3., 4., 5.].map(|r| [r; 2]));
        assert_eq!(paint.rotation.unwrap().transform(), expected);
    }
}

#[cfg(all(exact_native, not(exact_host_appkit)))]
#[test]
fn uikit_rotation_keeps_one_choice_per_mounted_row() {
    use exact_schema::StyleId::{Rotate, RotateAxis};
    let p = contract::compile(
        r#"component App:
  state turned = false
  action toggle:
    turned = !turned
  view:
    column:
      text "Arrow" rotate=(turned ? "x 45deg" : "none")
      for name in ["Left", "Right"] key=name:
        text name rotate=(turned == (name == "Left") ? "y 90deg" : "none")
"#,
    )
    .unwrap();
    let mut s = boot(&p, 1, Default::default(), exact_core_plan::StyleColumn::Ios).unwrap();
    let choices = |s: &exact_core_plan::Session| {
        [1, 2, 3].map(|i| {
            let row = s.reader().node_at(i).unwrap();
            assert_eq!(row.properties.style_choice(RotateAxis as u16), None);
            row.properties.style_choice(Rotate as u16).unwrap()
        })
    };
    let first = choices(&s);
    assert_ne!(first[1], first[2]);
    s.action(ActionsId(0), &[]).unwrap();
    let next = choices(&s);
    assert_ne!(next[0], first[0]);
    assert_eq!([next[1], next[2]], [first[2], first[1]]);
}

#[test]
fn typed_expression_and_parameter_reach_the_mounted_text() {
    let source = r#"type Label = {
  name: string,
}

component App:
  state model = Label(name="first")
  state visible = true
  state label = "old"
  action change(input: string):
    label = visible == true ? model.name + input : "hidden"
  view:
    text label
"#;
    let plan = contract::compile(source).unwrap();
    let p = Plan::decode(&plan.encode()).unwrap();
    assert!(
        admit(&p).unwrap().missing.is_empty(),
        "{:?}",
        admit(&p).unwrap().missing
    );
    let mut s = boot(&p, 1, Default::default(), exact_core_plan::StyleColumn::Web).unwrap();
    s.action(ActionsId(0), &[Value::str("!")]).unwrap();
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("first!")));
    assert_eq!(s.reader().node_at(0).unwrap().text, "first!");
}

#[test]
fn changing_the_guard_switches_only_the_active_slot_subscription() {
    let source = r#"component App
  state pick = true
  state a = "left"
  state b = "right"
  action right
    pick = false
  action editLeft
    a = "new left"
  action editRight
    b = "new right"
  view
    text (pick ? a : b)
"#;
    let p = contract::compile(source).unwrap();
    let mut s = boot(&p, 1, Default::default(), exact_core_plan::StyleColumn::Web).unwrap();
    let view =
        |s: &exact_core_plan::Session| s.reader().node_at(0).unwrap().text.try_string().unwrap();
    assert_eq!(view(&s), "left");
    for (action, expected) in [(0, "right"), (1, "right"), (2, "new right")] {
        s.action(ActionsId(action), &[]).unwrap();
        assert_eq!(view(&s), expected);
    }
}

#[test]
fn filtering_preserves_order_and_passes_the_original_index() {
    let source = r#"component App:
  state items = ["first", "skip", "last"]
  derive kept = items.filter((item, index) => index != 1 && item != "skip")
  view:
    text kept.join("|")
"#;
    let p = contract::compile(source).unwrap();
    let session = boot(&p, 1, Default::default(), exact_core_plan::StyleColumn::Web).unwrap();
    assert_eq!(session.reader().node_at(0).unwrap().text, "first|last");
}

#[test]
fn division_is_ieee_and_a_non_finite_quotient_refuses_the_turn() {
    let source = r#"component App
  state a = 7
  state b = 2
  derive q = a / b
  action zero
    b = 0
  action four
    b = 4
  view
    text `${q}`
"#;
    let p = contract::compile(source).unwrap();
    let p = Plan::decode(&p.encode()).unwrap();
    assert!(admit(&p).unwrap().missing.is_empty());
    let mut s = boot(&p, 1, Default::default(), exact_core_plan::StyleColumn::Web).unwrap();
    let text = |s: &exact_core_plan::Session| s.reader().node_at(0).unwrap().text;
    assert_eq!(text(&s), "3.5");
    let refused = s.action(ActionsId(0), &[]).unwrap_err();
    // Refused as the reference refuses it: the derive holds a number that is not finite.
    let cause = format!("{refused:?}");
    assert!(
        cause.contains("NonFiniteDerive { name: \"q\" }"),
        "7 / 0: {cause}"
    );
    assert_eq!(text(&s), "3.5");
    assert_eq!(s.slot(SlotsId(1)), Some(&Value::Number(2.)));
    s.action(ActionsId(1), &[]).unwrap();
    assert_eq!(text(&s), "1.75");
}

#[path = "expressions/keyed.rs"]
mod keyed;
#[path = "expressions/rotation.rs"]
mod rotation;

#[test]
fn a_dialog_whose_dataset_cannot_be_read_keeps_the_backdrop_of_its_plan() {
    use exact_core_plan::backdrops::has_backdrops;
    use exact_plan::{builder::PlanBuilder, BindingKind};
    for (rows, declared) in [
        ("", false),
        (
            "      ::backdrop:\n        background-color=\"red\"\n",
            true,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state raw = \"payload\"\n  view:\n    dialog aria-label=\"Edit\" data-note=raw:\n{rows}      text \"Draft\"\n"
        ))
        .unwrap();
        assert_eq!(has_backdrops(&plan), declared);
        let mut builder = PlanBuilder::from_plan(plan);
        let mut asm = exact_plan::asm::Asm::new();
        asm.load_slot(SlotsId(0));
        let opaque = builder.code(asm);
        let mut plan = builder.finish().unwrap();
        plan.bindings
            .to_mut()
            .iter_mut()
            .find(|b| b.kind == BindingKind::Prop && b.id == exact_schema::PropId::Dataset as u16)
            .unwrap()
            .expr = opaque;
        assert_eq!(
            has_backdrops(&Plan::decode(&plan.encode()).unwrap()),
            declared
        );
    }
}
