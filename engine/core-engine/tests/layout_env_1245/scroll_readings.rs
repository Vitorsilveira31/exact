//! What an app reads of a scroll view: its margins, origins and zoom.
use super::*;

#[test]
fn swapping_scroll_ids_retires_both_view_and_scroll_measurements() {
    use exact_engine_api::ScrollMeasurement;
    let plan = compile(
        r#"
type Insets = { top: number, right: number, bottom: number, left: number }
type Adjust = { adjustedContentInset: Insets }
type Guide = { readableContentGuide: Insets? }
type Box = { scroll: Adjust?, observations: Guide? }
fn guide(b: Box) -> number = match b.observations { case some(o) => match o.readableContentGuide { case some(g) => g.top, case none => -1 }, case none => -1 }
fn top(b: Box) -> number = match b.scroll { case some(s) => s.adjustedContentInset.top, case none => -1 }
component App
  state swap = false
  action flip
    swap = !swap
  resource a = exactGeometry("a") as shape Box
  resource b = exactGeometry("b") as shape Box
  view
    column
      scroll id=(swap ? "b" : "a") testId="first" height=40
        column height=100
      scroll id=(swap ? "a" : "b") testId="second" height=40
        column height=100
      text `${top(a)},${top(b)}` testId="answer"
      text `${guide(a)},${guide(b)}` testId="guides"
      button "Swap" press=flip testId="flip"
"#,
    );
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let first = mounted(&mut engine, &scene, "first");
    let second = mounted(&mut engine, &scene, "second");
    for order in [[first, second], [second, first]] {
        assert_eq!(node_text(&mut engine, &scene, "answer"), "-1,-1");
        assert_eq!(node_text(&mut engine, &scene, "guides"), "-1,-1");
        assert_eq!(engine.next_view_geometry(&mut 0), Some((order[0], 2)));
        assert_eq!(engine.next_scroll_geometry(&mut 0), Some((order[0], 1)));
        for (id, top) in [(second, 47.), (first, 20.)] {
            let inset = SafeAreaInsets {
                top,
                ..Default::default()
            };
            assert_eq!(
                engine.update_view_geometry(
                    scene.header.revision,
                    id,
                    LayoutRegions::default(),
                    Some(inset),
                    None,
                    0
                ),
                Verdict::Accepted
            );
            let sample = ScrollMeasurement {
                adjusted: inset,
                ..Default::default()
            };
            assert_eq!(
                engine.update_scroll_geometry(scene.header.revision, id, Some(sample)),
                Verdict::Accepted
            );
        }
        sync_snapshot(&mut engine, &mut scene);
        let expected = if order[0] == first { "20,47" } else { "47,20" };
        assert_eq!(node_text(&mut engine, &scene, "answer"), expected);
        assert_eq!(node_text(&mut engine, &scene, "guides"), expected);
        let node = node_id(&mut engine, "flip");
        engine.post(exact_engine_api::Event::Press { node });
        assert_eq!(engine.run(), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
    }
}

#[test]
fn frame_and_document_origins_select_independent_axes() {
    use exact_engine_api::{ScrollMeasurement, SegmentRect};
    let plan = compile(
        r#"
type Across = { x: number }
type Down = { y: number }
type Guides = { frameLayoutGuide: Down, contentLayoutGuide: Across }
type Box = { scroll: Guides? }
component App
  resource box = exactGeometry("port") as shape Box
  view
    column
      scroll id="port" height=100
        column height=300
      text (match box.scroll { case some(s) => `${s.frameLayoutGuide.y},${s.contentLayoutGuide.x}`, case none => "absent" }) testId="answer"
"#,
    );
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let (id, fields) = engine.next_scroll_geometry(&mut 0).unwrap();
    assert_eq!(fields, 2 | 4 | 16 | 32);
    for (y, x, answer) in [
        (3.5, -4., "3.5,-4"),
        (4.5, -4., "4.5,-4"),
        (4.5, -6., "4.5,-6"),
    ] {
        let mut sample = ScrollMeasurement {
            frame: SegmentRect::new(12., y, 200., 100.),
            content: SegmentRect::new(x, 7., 200., 300.),
            ..Default::default()
        };
        assert_eq!(
            engine.update_scroll_geometry(scene.header.revision, id, Some(sample)),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "answer"), answer);
        sample.frame.x += 1.;
        sample.content.y -= 1.;
        assert_eq!(
            engine.update_scroll_geometry(scene.header.revision, id, Some(sample)),
            Verdict::Idle
        );
    }
}

#[cfg(exact_native)]
#[test]
fn mounted_scroll_margins_leave_safe_corners_with_the_owner() {
    let plan = compile(
        r#"
type Insets = { top: number }
type Regions = { layoutMargins: Insets?, safeAreaCorners: Insets? }
type Box = { observations: Regions? }
fn top(i: Insets?) -> number = match i { case some(e) => e.top, case none => -1 }
fn describe(b: Box) -> string = match b.observations { case some(o) => `${top(o.layoutMargins)} ${top(o.safeAreaCorners)}`, case none => "missing" }
component App
  resource port = exactGeometry("port") as shape Box
  view
    column
      scroll id="port" height=120 testId="port"
        column height=300
      text describe(port) testId="regions"
"#,
    );
    let mut sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let id = mounted(&mut engine, &scene, "port");
    assert_eq!(node_text(&mut engine, &scene, "regions"), "-1 -1");
    let mut local = LayoutRegions::some([[0.; 4]; 5]);
    local.edges[1][0] = 8.5;
    assert_eq!(
        engine.update_view_geometry(scene.header.revision, id, local, None, None, 0),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "regions"), "8.5 -1");
    assert_eq!(engine.next_view_geometry(&mut 0), Some((id, 0b101)));
    local.edges[0][0] = 37.;
    assert_eq!(
        engine.update_view_geometry(scene.header.revision, id, local, None, None, 0),
        Verdict::Idle
    );
    local.edges[3][0] = 15.;
    assert_eq!(
        engine.update_view_geometry(scene.header.revision, id, local, None, None, 0),
        Verdict::Idle
    );
    assert!(engine.take_revision().unwrap().is_none());
    for (corner, expected) in [(0., "8.5 0"), (12.25, "8.5 12.25")] {
        sample.regions = LayoutRegions::some([[corner; 4]; 5]);
        engine.resize_with_sample(sample);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "regions"), expected);
    }
}

#[test]
fn page_zoom_changes_layout_without_changing_the_native_reading() {
    use exact_engine_api::{InsetViewport, WindowFrames, WindowInsets};
    let plan = compile(
        r#"
type Insets = { top: number }
type Entry = { insets: Insets? }
type Chain = { generation: number, entries: Entry[]? }
fn readings(c: Chain) -> string = match c.entries { case some(es) => es.map(e => match e.insets { case some(i) => `${i.top}`, case none => "-" }).join(","), case none => "absent" }
component App
  resource chain = exactNativeChain("port") as shape Chain
  view
    column
      scroll id="port" height="env(safe-area-inset-top)" testId="port"
        column height=300
      text readings(chain) testId="native"
      text `${chain.generation}` testId="stamp"
"#,
    );
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(800., 600.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let session = SegmentRect::new(0., 0., 800., 600.);
    let inset = |top| SafeAreaInsets {
        top,
        ..Default::default()
    };
    let mut stamp = None;
    for zoom in [1_f64, 1.5, 1.1, 0.75, 1.] {
        let viewport = sample_at((800. / zoom) as f32, (600. / zoom) as f32).viewport();
        let window = WindowInsets {
            content: Some(inset(52.)),
            screen: Some(inset(24.)),
            frames: Some(WindowFrames {
                session,
                content: session,
                content_safe: inset(52.),
                page_zoom: zoom,
                ..Default::default()
            }),
            ..Default::default()
        };
        assert_eq!(
            engine.resize_with_window_insets(viewport, inset(52.), window),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(
            node_text(&mut engine, &scene, "native"),
            "52,52,52,52,52,24"
        );
        let current = node_text(&mut engine, &scene, "stamp");
        if let Some(first) = &stamp {
            assert_eq!(&current, first);
        } else {
            stamp = Some(current);
        }
        let height = node_frame(&mut engine, &scene, "port").3;
        assert!((height - (52. / zoom) as f32).abs() <= 1. / 64.);
    }
}

#[test]
fn resting_touch_changes_phase_without_movement() {
    use exact_core_plan::AdmissionHost::{AndroidCanvas, AppKit, Gtk};
    use exact_engine_api::ScrollMeasurement;
    let plan = compile(
        r#"
type Port = { phase: string }
type Card = { scroll: Port? }
component App:
  resource card = exactGeometry("card") as shape Card
  view:
    scroll id="card" height=160:
      text (card.scroll?.phase ?? "absent") testId="phase"
"#,
    );
    let mut inputs = host(sample_at(402., 874.).viewport());
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut links = exact_core_link::dynamic_images(inputs.column);
    for target in [AndroidCanvas, AppKit, Gtk] {
        let report = links.admit_on(target, &plan, |_, _| {}).unwrap();
        assert!(report
            .missing
            .contains_key("resource.exactGeometry.scroll.phase"));
    }
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::selected(&plan, 1, inputs, links).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let (id, fields) = engine.next_scroll_geometry(&mut 0).unwrap();
    assert_eq!(fields, 128);
    for (phase, text) in [
        (0, "idle"),
        (1, "tracking"),
        (0, "idle"),
        (2, "interacting"),
        (3, "decelerating"),
        (4, "animating"),
        (0, "idle"),
    ] {
        let sample = ScrollMeasurement {
            phase,
            ..Default::default()
        };
        assert_eq!(
            engine.update_scroll_geometry(scene.header.revision, id, Some(sample)),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "phase"), text);
        assert_eq!(
            engine.update_scroll_geometry(scene.header.revision, id, Some(sample)),
            Verdict::Idle
        );
    }
}
