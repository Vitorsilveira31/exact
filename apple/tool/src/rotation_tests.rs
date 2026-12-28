use super::*;

#[test]
fn uikit_rotation_preflight_accounts_for_a_requested_canvas_drawer() {
    let (app, plan) = compile_ios_plan(
        r#"component App:
  state turned = true
  view:
    column:
      canvas surface=rectangle(2) width=12 height=12
      view rotate=(turned ? "x 40deg" : "none")
      view -exact-layout-transition="120ms ease"
"#,
    );
    assert!(crate::selection::style_refusals(&plan).is_empty());
    fs::create_dir(app.path().join("data")).unwrap();
    fs::write(app.path().join("data/Cargo.toml"), "").unwrap();
    for links in [false, true] {
        let errors = check_ios_plan(&plan, app.path(), false, links).unwrap_err();
        for (field, attr) in [
            ("host.ios.node.2.style.rotate", "rotate"),
            (
                "host.ios.node.3.style.layout_transition",
                "-exact-layout-transition",
            ),
        ] {
            let failure = errors.iter().find(|r| r.key.as_deref() == Some(field));
            assert!(
                failure
                    .and_then(|r| r.guidance.as_deref())
                    .is_some_and(|hint| hint.contains(attr) && hint.contains("drawer")),
                "{errors:?}"
            );
        }
    }
}

#[test]
fn uikit_rotation_checks_the_box_of_a_vector_root() {
    for (style, expected) in [
        (r#"scale=2 transform-origin="left""#, &[][..]),
        (r#"rotate=(on ? "90deg" : "none")"#, &[]),
        (r#"rotate=(angle.trim().isEmpty() ? "none" : "90deg")"#, &[]),
        ("rotate=angle", &[(0, "rotate"), (0, "rotate_axis")]),
        (
            r#"rotate=(on ? "90deg" : "none") transform-origin="left""#,
            &[(0, "transform_origin")],
        ),
    ] {
        let (app, plan) = compile_ios_plan(&format!(
            r##"component App:
  state on = true
  state angle = "45deg"
  view:
    svg viewBox="0 0 10 10" width="10" height="10" {style}:
      path d="M0 0 L10 10" stroke="#000" stroke-width=2
"##
        ));
        assert!(crate::selection::vector_sites(&plan).contains(&0));
        let valid = expected.is_empty();
        assert_eq!(crate::selection::style_refusals(&plan), expected);
        assert_eq!(
            exact_apple_stamp::classify::uikit_style_refusals(&plan),
            expected
        );
        let admission = exact_core_link::admit_ios(&plan, true);
        assert_eq!(admission.is_ok(), valid, "{admission:?}");
        for &(_, name) in expected {
            assert!(
                admission.as_ref().unwrap_err().contains(name),
                "{admission:?}"
            );
        }
        for links in [false, true] {
            let preflight = check_ios_plan(&plan, app.path(), false, links);
            assert_eq!(preflight.is_ok(), valid, "{preflight:?}");
            for &(_, name) in expected {
                let key = format!("host.ios.node.0.style.{name}");
                let (_, guidance) = format_refusal_guidance(&format!("value.style.{name}"));
                if name == "transform_origin" {
                    let hint = guidance.as_deref().expect("missing scale pivot guidance");
                    assert!(
                        hint.contains("transform-origin") && hint.contains("wrapper"),
                        "{hint}"
                    );
                }
                assert!(
                    preflight
                        .as_ref()
                        .unwrap_err()
                        .iter()
                        .any(|r| r.key.as_ref() == Some(&key) && r.guidance == guidance),
                    "{preflight:?}"
                );
            }
        }
        if valid && style.starts_with("rotate") {
            assert_eq!(
                crate::selection::style_refusals_for_product(&plan, false, true),
                [(0, "rotate")]
            );
        }
    }
}

#[test]
fn uikit_rotation_guides_a_component_prop_to_its_caller() {
    let source = |wrapper, label| {
        format!(
            r#"component App:
  state turned = true
  view:
    column:
      view {wrapper}:
        Chevron(open=turned)
      Chevron(open=false)
component Chevron(open: bool):
  view:
    text (open ? "Up" : "Down") {label}
"#
        )
    };
    let body = source("", r#"rotate=(open ? "90deg" : "none")"#);
    let caller = source(r#"rotate=(turned ? "90deg" : "none")"#, "");
    let (app, _) = compile_ios_plan(&body);
    let framed = |s: &str| contract::compile_at_tier(s, contract::ComponentTier::Frames).unwrap();
    let plan = framed(&body);
    assert!(!plan.component_defs.is_empty());
    let errors = check_ios_plan(&plan, app.path(), false, false).unwrap_err();
    assert!(
        errors.iter().any(|r| {
            r.key
                .as_deref()
                .is_some_and(|k| k.ends_with(".style.rotate"))
                && r.guidance
                    .as_deref()
                    .is_some_and(|s| s.contains("caller") && s.contains("prop"))
        }),
        "{errors:?}"
    );
    check_ios_plan(&framed(&caller), app.path(), false, true).unwrap();
}

#[test]
fn uikit_rotation_refusals_agree_before_product_links_are_checked() {
    use exact_plan::Opcode;
    use exact_schema::StyleId::{Rotate, RotateAxis};
    let (app, base) = compile_ios_plan(
        r#"component App:
  state turned = false
  state raw = "{}"
  view:
    view gesture="pan" rotate=(turned ? "90deg" : "none")
"#,
    );
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(base);
    let opacity = builder.constant(&exact_plan::Value::Number(1.));
    let other = builder.constant(&exact_plan::Value::str("-30deg"));
    let mut opaque = exact_plan::asm::Asm::new();
    opaque.load_slot(exact_plan::SlotsId(1));
    let dataset = builder.code(opaque);
    let plan = builder.finish().unwrap();
    let field = |style| {
        plan.bindings
            .iter()
            .position(|b| b.kind == BindingKind::Style && b.id == style as u16)
            .unwrap()
    };
    let (angle, axis) = (field(Rotate), field(RotateAxis));
    let check =
        |plan: &Plan, expected: &[(u32, &str)]| {
            let wire = Plan::decode(&plan.encode()).unwrap();
            assert_eq!(crate::selection::style_refusals(&wire), expected);
            let preflight = check_ios_plan(&wire, app.path(), false, false);
            assert_eq!(preflight.is_ok(), expected.is_empty(), "{preflight:?}");
            for &(node, field) in expected {
                let key = format!("value.style.{field}");
                let (reported, guidance) = format_refusal_guidance(&key);
                assert_eq!(reported.as_deref(), Some(key.as_str()));
                let hint = guidance.unwrap();
                assert!(hint.contains("literal") && hint.contains("z axis"));
                let site = format!("host.ios.node.{node}.style.{field}");
                assert!(preflight.as_ref().unwrap_err().iter().any(|r| {
                    r.key.as_ref() == Some(&site) && r.guidance.as_ref() == Some(&hint)
                }));
            }
            assert_eq!(
                exact_apple_stamp::classify::uikit_style_refusals(&wire),
                expected
            );
            assert_eq!(
                exact_core_link::admit_ios(&wire, false).is_ok(),
                expected.is_empty()
            );
        };
    check(&plan, &[]);
    let mut missing = plan.clone();
    missing.bindings.to_mut()[axis].id = exact_schema::StyleId::Opacity as u16;
    missing.bindings.to_mut()[axis].expr = opacity;
    check(&missing, &[(0, "rotate")]);
    let both = [(0, "rotate"), (0, "rotate_axis")];
    let mut mismatch = plan.clone();
    mismatch.bindings.to_mut()[axis].expr = other;
    check(&mismatch, &both);
    let mut invalid = plan.clone();
    let pc = plan
        .binding(exact_plan::BindingsId(angle as u32))
        .expr
        .offset as usize;
    assert_eq!(plan.code[pc], Opcode::LoadSlot as u8);
    invalid.code.to_mut()[pc] = Opcode::Str as u8;
    check(&invalid, &both);
    let mut unknown = plan;
    unknown
        .bindings
        .to_mut()
        .iter_mut()
        .find(|b| b.kind == BindingKind::Prop && b.id == exact_schema::PropId::Dataset as u16)
        .unwrap()
        .expr = dataset;
    check(&unknown, &both);
    let hints = check_ios_plan(&unknown, app.path(), false, false).unwrap_err();
    assert!(hints.iter().any(|r| r
        .guidance
        .as_ref()
        .is_some_and(|hint| hint.contains("dataset"))));
}

#[test]
fn uikit_rotation_on_a_photo_target_reports_the_affected_node() {
    let (app, plan) = compile_ios_plan(
        r#"component App:
  state width = 0
  action measure(w: number, h: number, pw: number, ph: number):
    width = w
  action release(dx: number, dy: number, scale: number, vx: number, vy: number, vs: number):
    width = scale
  view:
    column overflow="hidden":
      column id="target" width="100%" height="100%" box-sizing="border-box" rotate=(width > 0 ? "30deg" : "none"):
        column transformDragFor="target" transformgeometry=measure transformrelease=release
"#,
    );
    let preflight = check_ios_plan(&plan, app.path(), false, false);
    let expected = vec![(1, "rotate")];
    assert_eq!(crate::selection::style_refusals(&plan), expected);
    assert_eq!(
        exact_apple_stamp::classify::uikit_style_refusals(&plan),
        expected
    );
    assert!(preflight.unwrap_err().iter().any(|r| {
        r.key.as_deref() == Some("host.ios.node.1.style.rotate")
            && r.guidance
                .as_ref()
                .is_some_and(|hint| hint.contains("transformDragFor"))
    }));
}
