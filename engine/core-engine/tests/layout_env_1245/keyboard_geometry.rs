//! `keyboardgeometrychange`, which reports the height of a keyboard at rest.
use super::*;

#[test]
fn keyboard_geometry_only_on_root_main() {
    for root in ["column", "main:\n      column", "column:\n      main"] {
        let src = format!("component App:\n  action ping():\n    let x = 1\n  view:\n    {root} keyboardgeometrychange=ping\n");
        let error = contract::compile(&src).err().expect("invalid subscription");
        assert_eq!(error.id, "lower-keyboardgeometrychange-root", "{error}");
    }
}

#[test]
fn keyboard_geometry_follows_committed_overlap_only_at_rest() {
    let plan = compile(
        r#"type Viewport = { keyboardHeight: number }
component App:
  resource vp = exactViewport() as shape Viewport
  state seen = "start:"
  action rested(e: KeyboardGeometryEvent):
    seen = `${seen}${e.height}/${vp.keyboardHeight};`
  view:
    main keyboardgeometrychange=rested:
      text seen testId="seen"
"#,
    );
    let mut sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(engine.keyboard_settled(0.), Verdict::Idle);
    for bad in [-1., f32::NAN, f32::INFINITY] {
        assert_eq!(engine.keyboard_settled(bad), Verdict::AppRefused);
    }
    for height in [100., 291.] {
        sample.keyboard_height = height;
        engine.resize_placed(sample, height);
    }
    assert_eq!(engine.keyboard_settled(100.), Verdict::Idle);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "seen"), "start:");
    for height in [291., 336.5, 0.] {
        sample.keyboard_height = height;
        engine.resize_placed(sample, height);
        assert_eq!(engine.keyboard_settled(height), Verdict::Accepted);
        engine.resize_placed(sample, 0.);
        assert_eq!(engine.keyboard_settled(height), Verdict::Idle);
        sync_snapshot(&mut engine, &mut scene);
    }
    assert_eq!(
        node_text(&mut engine, &scene, "seen"),
        "start:291/291;336.5/336.5;0/0;"
    );
}

#[test]
fn keyboard_geometry_can_omit_event_and_cancel_dismissal() {
    let plan = compile(
        r#"component App:
  state count = 0
  action ping():
    count = count + 1
  view:
    main keyboardgeometrychange=ping:
      text `${count}` testId="count"
"#,
    );
    let mut sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    sample.keyboard_height = 291.;
    engine.resize_placed(sample, 0.);
    assert_eq!(engine.keyboard_settled(291.), Verdict::Accepted);
    for height in [100., 0., 291.] {
        sample.keyboard_height = height;
        engine.resize_placed(sample, 0.);
    }
    assert_eq!(engine.keyboard_settled(291.), Verdict::Idle);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "count"), "1");
}
