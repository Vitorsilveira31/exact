//! Rotations on the UIKit host.
use super::*;

fn build(source: &str, column: StyleColumn) -> Result<CoreEngine, String> {
    build_plan(compile(source), column)
}

fn build_plan(plan: exact_plan::Plan, column: StyleColumn) -> Result<CoreEngine, String> {
    let host = HostInputs {
        viewport: exact_engine_api::DEFAULT_VIEWPORT,
        platform: Box::new(FixedMeasure),
        column,
    };
    CoreEngine::new(plan, 1, host)
}

fn open_ios(source: &str) -> (CoreEngine, Snapshot) {
    let mut engine = build(source, StyleColumn::Ios).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut scene);
    (engine, scene)
}

fn rotation(scene: &Snapshot, node: u32) -> Option<([f32; 3], f32)> {
    scene
        .row::<exact_scene::Transform>(node)
        .map(|(r, _)| ([r.axis_x, r.axis_y, r.axis_z], r.angle))
}

#[test]
fn carousel_pan_publishes_one_translation_and_angle_per_sample() {
    use exact_scene::{NativeEvent, Target, Transform};
    let (mut engine, mut scene) = open_ios(include_str!(
        "../../../../../apps/apple-gestures/carousel.contract"
    ));
    let track = find_by_test_id(&mut engine, "carousel");
    let card = find_by_test_id(&mut engine, "photo");
    let generation = scene.item(track).unwrap().node.generation;
    for (delta, x, angle) in [
        (-100, -100., -12.5),
        (70, -30., -3.75),
        (30, 0., 0.),
        (100, 100., 12.5),
    ] {
        let event = Event::Native {
            target: Target::new(scene.header.revision, track, generation),
            kind: NativeEvent::named("pan").unwrap(),
            request: 0,
            value: format!("{delta},0"),
        };
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        let pose = scene.row::<Transform>(card).map(|(r, _)| (r.tx, r.angle));
        assert_eq!(pose.unwrap_or_default(), (x, angle));
    }
}

#[test]
fn uikit_rotation_uses_the_selected_native_presenter() {
    let source = "component App:\n  view:\n    text \"Arrow\" rotate=\"45deg\"\n";
    let (_, scene) = open_ios(source);
    assert_eq!(
        rotation(&scene, scene.tables().roots[0]),
        Some(([0., 0., 1.], 45.))
    );
    if exact_core_plan::AdmissionHost::CURRENT == exact_core_plan::AdmissionHost::Portable {
        assert!(build(source, StyleColumn::Web)
            .err()
            .unwrap()
            .contains("style.rotate"));
    }
    let gesture = r#"component App:
  state tilted = false
  view:
    view gesture="pan" rotate=(tilted ? "x 40deg" : "0 0 -1 30deg")
"#;
    assert!(build(gesture, StyleColumn::Ios)
        .err()
        .unwrap()
        .contains("value.style.rotate"));
}

#[test]
fn uikit_rotation_ignores_an_escaped_quote_in_a_dataset_key() {
    let plan = contract::compile(
        r#"component App:
  state turned = false
  action toggle:
    turned = !turned
  view:
    column:
      button "Turn" press=toggle testId="turn"
      view data-a="pan" rotate=(turned ? "x 40deg" : "none") testId="target"
"#,
    )
    .unwrap();
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(plan);
    let mut props = exact_plan::asm::Asm::new();
    props
        .str(builder.str("a\"exact-gesture"))
        .str(builder.str("pan"))
        .native_props(1);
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
    let wire = exact_plan::Plan::decode(&plan.encode()).unwrap();
    let mut engine = build_plan(wire, StyleColumn::Ios).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut scene);
    let [turn, target] = ["turn", "target"].map(|id| find_by_test_id(&mut engine, id));
    assert_eq!(rotation(&scene, target), None);
    assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(rotation(&scene, target), Some(([1., 0., 0.], 40.)));
    assert!(scene.row::<exact_scene::Gesture>(target).is_none());
}

#[test]
fn uikit_rotation_in_a_stateless_fill_reads_its_callers_item() {
    let plan = contract::compile_at_tier(
        r#"component App:
  view:
    column:
      for name in ["Left", "Right"] key=name:
        Panel():
          text name testId=name rotate=(name == "Left" ? "90deg" : "none")
        Panel():
          text name
component Panel:
  slot
  view:
    view:
      children
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert_eq!(plan.component_use_frames.len(), 2);
    let mut engine = build_plan(plan, StyleColumn::Ios).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut scene);
    let poses = ["Left", "Right"].map(|id| rotation(&scene, find_by_test_id(&mut engine, id)));
    assert_eq!(poses, [Some(([0., 0., 1.], 90.)), None]);
}

#[test]
fn uikit_rotation_in_a_slot_fill_changes_with_its_callers_item() {
    let plan = contract::compile_at_tier(
        r#"component App:
  state turned = false
  action toggle:
    turned = !turned
  view:
    column:
      for name in ["Left", "Right"] key=name:
        Panel():
          text name testId=name rotate=(turned == (name == "Left") ? "90deg" : "none")
        Panel():
          button "Turn" press=toggle testId=`${name}-turn`
component Panel:
  slot
  view:
    view:
      children
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert_eq!(plan.component_use_frames.len(), 2);
    let mut engine = build_plan(plan, StyleColumn::Ios).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut scene);
    let [turn, left, right] =
        ["Left-turn", "Left", "Right"].map(|s| find_by_test_id(&mut engine, s));
    let pose = Some(([0., 0., 1.], 90.));
    assert_eq!([left, right].map(|n| rotation(&scene, n)), [None, pose]);
    assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!([left, right].map(|n| rotation(&scene, n)), [pose, None]);
}

#[test]
fn uikit_rotation_preserves_literal_axes_and_the_planar_gesture_sign() {
    let (mut engine, scene) = open_ios(
        r#"component App:
  view:
    column:
      text "a" rotate="1 2 3 0.25turn" testId="first"
      text "b" rotate="0.25turn 1 2 3" testId="last"
      text "c" rotate="none" testId="idle"
      view gesture="pan" rotate="0 0 -1 30deg" testId="pan"
"#,
    );
    for id in ["first", "last"] {
        let node = find_by_test_id(&mut engine, id);
        assert_eq!(rotation(&scene, node), Some(([1., 2., 3.], 90.)));
    }
    assert_eq!(rotation(&scene, find_by_test_id(&mut engine, "idle")), None);
    let pan = find_by_test_id(&mut engine, "pan");
    assert_eq!(rotation(&scene, pan), None);
    assert_eq!(
        scene.row::<exact_scene::Gesture>(pan).unwrap().0.rotate,
        -30.
    );
}

#[test]
fn uikit_rotation_follows_direct_and_derived_viewport_comparisons() {
    let (mut engine, mut scene) = open_ios(
        r#"type Screen = { width: number }
component App:
  resource screen = exactViewport() as shape Screen
  derive wide = screen.width >= 600
  view:
    column:
      text("A", testId="direct", rotate=screen.width >= 600 ? "-90deg" : "90deg")
      text("B", testId="derived", rotate=wide ? "-90deg" : "90deg")
"#,
    );
    let labels = ["direct", "derived"].map(|id| find_by_test_id(&mut engine, id));
    let poses = |scene: &Snapshot| labels.map(|node| rotation(scene, node));
    let z = [0., 0., 1.];
    assert_eq!(poses(&scene), [Some((z, 90.)); 2]);
    for (width, angle) in [(600., -90.), (599., 90.)] {
        let viewport = Viewport {
            width,
            ..exact_engine_api::DEFAULT_VIEWPORT
        };
        assert_eq!(engine.resize(viewport), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert_eq!(poses(&scene), [Some((z, angle)); 2]);
    }
}

#[test]
fn uikit_rotation_follows_a_trimmed_query_and_clears_both_fields() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state query = " "
  action change:
    query = query == "North" ? "" : "North"
  view:
    column:
      button "Change" press=change testId="change"
      text "Next" testId="arrow" rotate=(query.trim().isEmpty() ? "none" : "y 90deg")
"#,
    );
    let [change, arrow] = ["change", "arrow"].map(|id| find_by_test_id(&mut engine, id));
    assert_eq!(rotation(&scene, arrow), None);
    for pose in [Some(([0., 1., 0.], 90.)), None] {
        assert_eq!(engine.post(Event::Press { node: change }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert_eq!(rotation(&scene, arrow), pose);
    }
}

#[test]
fn uikit_rotation_tracks_short_circuit_inputs_when_the_active_guard_changes() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state enabled = false
  state turned = false
  state expected = true
  action enable:
    enabled = !enabled
  action turn:
    turned = !turned
  view:
    column:
      button "Enable" press=enable testId="enable"
      button "Turn" press=turn testId="turn"
      text "Both" testId="both" rotate=(enabled && turned ? "90deg" : "none")
      text "Either" testId="either" rotate=(enabled || turned ? "30deg" : "none")
      text "Pair" testId="pair" rotate=(expected == (enabled && turned) ? "90deg" : "none")
      text "Single" testId="single" rotate=(expected == (enabled || turned) ? "30deg" : "none")
"#,
    );
    let [enable, turn, both, either, pair, single] =
        ["enable", "turn", "both", "either", "pair", "single"]
            .map(|id| find_by_test_id(&mut engine, id));
    assert!(rotation(&scene, both).is_none() && rotation(&scene, either).is_none());
    for (node, and, or) in [
        (turn, false, true),
        (enable, true, true),
        (turn, false, true),
        (enable, false, false),
        (enable, false, true),
        (turn, true, true),
    ] {
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert_eq!(rotation(&scene, both), and.then_some(([0., 0., 1.], 90.)));
        assert_eq!(rotation(&scene, either), or.then_some(([0., 0., 1.], 30.)));
        assert_eq!(rotation(&scene, pair), rotation(&scene, both));
        assert_eq!(rotation(&scene, single), rotation(&scene, either));
    }
}

#[test]
fn uikit_rotation_checks_the_sign_of_literal_items_and_payloads() {
    let (mut engine, scene) = open_ios(
        r#"component App:
  view:
    column:
      for n in [-1, 1] key=n:
        text "Item" testId=(n < 0 ? "negative" : "positive") rotate=(n < 0 ? 90 : 30)
      match some(-1):
        some(n):
          text "Value" testId="payload" rotate=(n < 0 ? 60 : 30)
        none:
          text "Empty"
"#,
    );
    for (id, angle) in [("negative", 90.), ("positive", 30.), ("payload", 60.)] {
        let node = find_by_test_id(&mut engine, id);
        assert_eq!(rotation(&scene, node), Some(([0., 0., 1.], angle)));
    }
}

#[test]
fn uikit_rotation_preserves_the_single_result_of_a_choice() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state turned = false
  action turn:
    turned = !turned
  view:
    column:
      button (turned ? "Back" : "Turn") press=turn testId="turn"
      text "Fixed" testId="fixed" rotate=(turned ? "30deg" : "30deg")
"#,
    );
    let node = find_by_test_id(&mut engine, "turn");
    let fixed = find_by_test_id(&mut engine, "fixed");
    let expected = Some(([0., 0., 1.], 30.));
    assert_eq!(rotation(&scene, fixed), expected);
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(rotation(&scene, fixed), expected);
}

#[test]
fn uikit_rotation_replays_nested_numeric_alternatives() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state a = true
  state b = false
  action first:
    a = !a
  action second:
    b = !b
  view:
    column:
      button "First" press=first testId="first"
      button "Second" press=second testId="second"
      text "Arrow" testId="arrow" rotate=(a ? -30 : (b ? 30 : 0))
"#,
    );
    let [first, second, arrow] =
        ["first", "second", "arrow"].map(|id| find_by_test_id(&mut engine, id));
    assert_eq!(rotation(&scene, arrow), Some(([0., 0., 1.], -30.)));
    for (node, degrees) in [(first, None), (second, Some(30.)), (first, Some(-30.))] {
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert_eq!(rotation(&scene, arrow), degrees.map(|d| ([0., 0., 1.], d)));
    }
}

#[test]
fn a_gesture_keeps_its_timing_when_only_the_timing_changes() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state still = false
  action toggle:
    still = !still
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      box testId="pan" gesture="pan" translate="30px 0px" transition=(still ? "none" : "translate 600ms linear")
"#,
    );
    let pan = find_by_test_id(&mut engine, "pan");
    let node = find_by_test_id(&mut engine, "toggle");
    for (step, curve) in [0, u32::MAX, 0].into_iter().enumerate() {
        if step != 0 {
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        let pose = scene.row::<exact_scene::Gesture>(pan).unwrap().0;
        let timing = scene
            .row::<exact_scene::Transform>(pan)
            .expect("gesture timing")
            .0;
        assert_eq!((pose.tx, timing.tx, timing.transitions), (30., 0., 4));
        assert_eq!(timing.translate_timing.curve, curve);
        if curve == 0 {
            assert_eq!(timing.translate_timing.duration, 0.6);
        }
    }
}

#[test]
fn photo_release_distinguishes_zero_rotation_from_an_unbound_angle() {
    let (mut engine, scene) = open_ios(
        r#"component App:
  state size = 1
  action released(x: number, y: number, s: number, vx: number, vy: number, vs: number):
    size = s
  view:
    column:
      view testId="free" gesture="photo-transform()" transformrelease=released scale=size
      view testId="upright" gesture="photo-transform()" transformrelease=released scale=size rotate=0
"#,
    );
    for (name, bound) in [("free", false), ("upright", true)] {
        let id = find_by_test_id(&mut engine, name);
        let row = scene.row::<exact_scene::Gesture>(id).unwrap().0;
        assert_eq!(row.style_mask & 4 != 0, bound, "{name}");
        assert_eq!(row.rotate, 0.);
    }
}

#[test]
fn uikit_rotation_selects_numeric_degrees_and_resets_a_gesture() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state turned = false
  action toggle:
    turned = !turned
  view:
    column:
      button "Turn" press=toggle testId="turn"
      text "Arrow" testId="arrow" rotate=(turned ? -22.5 : 45)
      view gesture="pan" testId="pan" rotate=(turned ? "none" : "0 0 -1 30deg")
"#,
    );
    let [turn, arrow, pan] = ["turn", "arrow", "pan"].map(|id| find_by_test_id(&mut engine, id));
    for (i, (degrees, gesture)) in [(45., -30.), (-22.5, 0.), (45., -30.)]
        .into_iter()
        .enumerate()
    {
        if i != 0 {
            assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        assert_eq!(rotation(&scene, arrow), Some(([0., 0., 1.], degrees)));
        assert_eq!(rotation(&scene, pan), None);
        let row = scene.row::<exact_scene::Gesture>(pan).unwrap().0;
        assert_ne!(row.style_mask & 4, 0);
        assert_eq!(row.rotate, gesture);
    }
}

#[test]
fn uikit_rotation_turns_only_the_expanded_keyed_disclosure() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state rows = ["a", "b"]
  state selected = ""
  action toggle(key: string):
    selected = selected == key ? "" : key
  view:
    column:
      for r in rows key=r:
        button r testId=`toggle-${r}` press=toggle(r)
        Disclosure(label=r, expanded=(r == selected))
component Disclosure(label: string, expanded: bool):
  view:
    image "symbol:forward-chevron" width=10 height=10 testId=label rotate=(expanded ? "90deg" : "0deg")
"#,
    );
    let [toggle, a, b] = ["toggle-b", "a", "b"].map(|id| find_by_test_id(&mut engine, id));
    let poses = |scene: &Snapshot| [a, b].map(|node| rotation(scene, node));
    assert_eq!(poses(&scene), [None, None]);
    for expected in [Some(([0., 0., 1.], 90.)), None] {
        assert_eq!(engine.post(Event::Press { node: toggle }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert_eq!(poses(&scene), [None, expected]);
    }
}

#[test]
fn uikit_rotation_choices_follow_each_mounted_label() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state turned = false
  action toggle:
    turned = !turned
  view:
    column:
      button "Turn" press=toggle testId="turn"
      text "Arrow" testId="arrow" rotate=(turned ? "0.25turn 1 2 3" : "-45deg")
      for name in ["left", "right"] key=name:
        text name testId=name rotate=(turned == (name == "left") ? "y 90deg" : "none")
"#,
    );
    let [turn, arrow, left, right] =
        ["turn", "arrow", "left", "right"].map(|id| find_by_test_id(&mut engine, id));
    for (step, turned) in [false, true, false].into_iter().enumerate() {
        if step > 0 {
            assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        let expected = if turned {
            ([1., 2., 3.], 90.)
        } else {
            ([0., 0., 1.], -45.)
        };
        assert_eq!(rotation(&scene, arrow), Some(expected));
        let (active, idle) = if turned { (left, right) } else { (right, left) };
        assert_eq!(rotation(&scene, active), Some(([0., 1., 0.], 90.)));
        assert_eq!(rotation(&scene, idle), None);
        assert_eq!(
            scene
                .row::<exact_scene::PaintOrder>(active)
                .map(|(r, _)| r.rank),
            Some(1)
        );
        assert!(scene.row::<exact_scene::PaintOrder>(idle).is_none());
    }
}

#[cfg(exact_vectors)]
#[test]
fn uikit_rotation_keeps_the_three_bound_svg_metrics_distinct() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state r = 4
  action bump:
    r = r + 1
  view:
    column:
      svg width=40 height=40 viewBox="0 0 100 100" testId="dial" rotate=(r == 5 ? "y 60deg" : "none"):
        circle testId="dot" cx=20 cy=20 r=r stroke="gray" stroke-width=(r + 2) stroke-opacity=(r == 5 ? 1 : 0.4)
      button "Change" testId="bump" press=bump
"#,
    );
    let [dial, dot, bump] = ["dial", "dot", "bump"].map(|id| find_by_test_id(&mut engine, id));
    for r in [4., 5., 6.] {
        if r != 4. {
            assert_eq!(engine.post(Event::Press { node: bump }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        let (circle, _) = scene.row::<exact_scene::VectorPaint>(dot).unwrap();
        assert_eq!(circle.radius, r);
        assert_eq!(circle.stroke_width, r + 2.);
        assert_eq!(circle.stroke_opacity, if r == 5. { 1. } else { 0.4 });
        assert_eq!(
            rotation(&scene, dial),
            (r == 5.).then_some(([0., 1., 0.], 60.))
        );
    }
}

#[test]
fn uikit_rotation_zero_stacks_and_none_restores_flow() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state idle = true
  action toggle:
    idle = !idle
  view:
    column:
      button "Turn" press=toggle testId="turn"
      text "A" testId="label" rotate=(idle ? "none" : "0deg")
      text "B"
"#,
    );
    let turn = find_by_test_id(&mut engine, "turn");
    let label = find_by_test_id(&mut engine, "label");
    for (step, rank) in [None, Some(1), None].into_iter().enumerate() {
        if step > 0 {
            assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        assert_eq!(rotation(&scene, label), None);
        assert_eq!(
            scene
                .row::<exact_scene::PaintOrder>(label)
                .map(|(r, _)| r.rank),
            rank
        );
    }
}

#[test]
#[cfg(feature = "development")]
fn uikit_rotation_preserves_the_current_choice_during_design_replacement() {
    let source = r#"component App:
  state turned = false
  state distance = 0
  action toggle:
    turned = !turned
    distance = distance + 0.75
  view:
    column:
      button "Turn" press=toggle testId="turn"
      text "Arrow" rotate=(turned ? "90deg" : "none") testId="label"
      text "Photo" testId="photo" translate=`${distance * 40}px 0px` rotate=(distance * 5)
      view height="17px" testId="marker"
"#;
    let mut plan = compile(source);
    let height = plan.strings.iter().position(|s| s == "17px").unwrap();
    plan.strings.set(height, "box.height");
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(plan);
    let token = builder.theme_token("box.height", "", "17px", 1, &[]);
    let mut plan = builder.finish().unwrap();
    let host = HostInputs {
        viewport: exact_engine_api::DEFAULT_VIEWPORT,
        platform: Box::new(FixedMeasure),
        column: StyleColumn::Ios,
    };
    let mut engine = CoreEngine::new(&plan, 1, host).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut scene);
    let marker = find_by_test_id(&mut engine, "marker");
    assert_eq!(scene.item(marker).unwrap().node.height, 17.);
    let photo = find_by_test_id(&mut engine, "photo");
    let pose = |scene: &Snapshot| {
        let (row, _) = scene.row::<exact_scene::Transform>(photo).unwrap();
        (row.tx, row.angle, row.axis_z)
    };
    let turn = find_by_test_id(&mut engine, "turn");
    let label = find_by_test_id(&mut engine, "label");
    assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(rotation(&scene, label), Some(([0., 0., 1.], 90.)));
    assert_eq!(pose(&scene), (30., 3.75, 1.));
    plan.strings
        .set(plan.theme[token.0 as usize].value.0 as usize, "29px");
    engine.replace_design_plan(&plan.encode()).unwrap();
    apply_next(&mut engine, &mut scene);
    assert_eq!(scene.item(marker).unwrap().node.height, 29.);
    assert_eq!(find_by_test_id(&mut engine, "label"), label);
    assert_eq!(rotation(&scene, label), Some(([0., 0., 1.], 90.)));
    assert_eq!(pose(&scene), (30., 3.75, 1.));
    assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(rotation(&scene, label), None);
    assert_eq!(pose(&scene), (60., 7.5, 1.));
}

#[test]
#[cfg(feature = "development")]
fn a_design_edit_keeps_the_factors_of_repeated_boxes() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state size = 0.5
  action grow:
    size = 0.75
  view:
    column:
      button "Grow" press=grow testId="grow"
      Bar(share=size, name="own")
      for n in [1, 2] key=n:
        view width=100 height=60 scale=`${n / 4} ${size}` testId=`row-${n}`

component Bar:
  props:
    share: number
    name: string
  view:
    view width=100 height=60 scale=`${share} 1` testId=name
"#,
    );
    let boxes = ["own", "row-1", "row-2"].map(|id| find_by_test_id(&mut engine, id));
    let shown = |scene: &Snapshot| {
        boxes.map(|node| {
            let (row, _) = scene.row::<exact_scene::Transform>(node).unwrap();
            [row.scale, row.scale_y]
        })
    };
    assert_eq!(shown(&scene), [[0.5, 1.], [0.25, 0.5], [0.5, 0.5]]);
    let plan = engine.plan().encode();
    engine.replace_design_plan(&plan).unwrap();
    apply_next(&mut engine, &mut scene);
    assert_eq!(shown(&scene), [[0.5, 1.], [0.25, 0.5], [0.5, 0.5]]);
    let grow = find_by_test_id(&mut engine, "grow");
    assert_eq!(engine.post(Event::Press { node: grow }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(shown(&scene), [[0.75, 1.], [0.25, 0.75], [0.5, 0.75]]);
}

#[test]
fn uikit_rotation_keeps_only_the_presenter_for_each_mounted_gesture() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state turned = true
  state optional = [some("pan"), none]
  action toggle:
    turned = !turned
  view:
    column:
      button "Turn" press=toggle testId="turn"
      for name in ["pan", "tap"] key=name:
        view testId=name gesture=name rotate=(turned ? "30deg" : "-15deg")
      for spec, i in optional key=i:
        view testId=`opt-${i}` gesture=spec rotate=(turned ? "30deg" : "-15deg")
"#,
    );
    let [turn, pan, tap, active, absent] =
        ["turn", "pan", "tap", "opt-0", "opt-1"].map(|s| find_by_test_id(&mut engine, s));
    for angle in [30., -15.] {
        if angle < 0. {
            assert_eq!(engine.post(Event::Press { node: turn }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        for node in [pan, tap, active] {
            assert_eq!(
                scene.row::<exact_scene::Gesture>(node).unwrap().0.rotate,
                angle
            );
            assert!(rotation(&scene, node).is_none());
        }
        assert!(scene.row::<exact_scene::Gesture>(absent).is_none());
        assert_eq!(rotation(&scene, absent), Some(([0., 0., 1.], angle)));
    }
}

#[test]
fn uikit_rotation_moves_with_an_optional_gesture() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state spec: string? = none
  action attach:
    spec = some("pan")
  action detach:
    spec = none
  view:
    column:
      button "Attach" press=attach testId="attach"
      button "Detach" press=detach testId="detach"
      view gesture=spec rotate="0 0 -1 45deg" scale=2 opacity=0.5 testId="target"
"#,
    );
    let target = find_by_test_id(&mut engine, "target");
    for id in [None, Some("attach"), Some("detach")] {
        if let Some(id) = id {
            let node = find_by_test_id(&mut engine, id);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        let active = id == Some("attach");
        assert_eq!(
            rotation(&scene, target),
            (!active).then_some(([0., 0., -1.], 45.))
        );
        assert_eq!(
            scene
                .row::<exact_scene::Transform>(target)
                .map(|(row, _)| row.scale),
            (!active).then_some(2.)
        );
        assert_eq!(
            scene.row::<exact_scene::Gesture>(target).map(|(row, _)| (
                row.rotate,
                row.scale,
                row.opacity,
                row.style_mask & 14
            )),
            active.then_some((-45., 2., 0.5, 14))
        );
        assert_eq!(
            scene.row::<exact_scene::Effect>(target).unwrap().0.opacity,
            0.5
        );
    }
}

#[test]
fn uikit_rotation_mounts_the_current_choice_and_leaves_unrelated_edits_alone() {
    let (mut engine, mut scene) = open_ios(
        r#"component App:
  state shown = false
  state turned = false
  state label = "old"
  action show:
    shown = true
  action toggle:
    turned = !turned
  action edit:
    label = "new"
  view:
    column:
      button "Show" press=show testId="show"
      button "Turn" press=toggle testId="turn"
      button "Edit" press=edit testId="edit"
      text label testId="label"
      if shown:
        text "Arrow" testId="arrow" rotate=(turned ? "x 45deg" : "y 90deg")
        view gesture="pan" testId="pan" rotate=(turned ? "30deg" : "none")
        view gesture="pan" testId="fixed" rotate="5deg"
"#,
    );
    let [turn, show, edit, label] =
        ["turn", "show", "edit", "label"].map(|id| find_by_test_id(&mut engine, id));
    for node in [turn, show] {
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
    }
    let arrow = find_by_test_id(&mut engine, "arrow");
    assert_eq!(rotation(&scene, arrow), Some(([1., 0., 0.], 45.)));
    let angles = ["pan", "fixed"].map(|id| {
        let node = find_by_test_id(&mut engine, id);
        scene.row::<exact_scene::Gesture>(node).unwrap().0.rotate
    });
    assert_eq!(angles, [30., 5.]);
    assert_eq!(engine.post(Event::Press { node: edit }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    let delta = engine.take_revision().unwrap().unwrap();
    assert!(delta.transforms.is_empty() && delta.gestures.is_empty());
    assert!(delta.stacking.is_empty());
    assert!(!delta
        .removals
        .iter()
        .any(|r| r.table == exact_scene::Table::Transform as u32
            || r.table == exact_scene::Table::Gesture as u32
            || r.table == exact_scene::Table::PaintOrder as u32));
    scene.apply(&delta).unwrap();
    assert_eq!(scene.row::<exact_scene::Text>(label).unwrap().1, "new");
}
