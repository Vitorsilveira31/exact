//! What a reader learns of the keyboard and of a bar beside it.
use super::*;

#[test]
fn geometry_resource_tracks_keyboard_guide_without_resizing_the_owner() {
    use exact_core_plan::NativeBand;
    let plan = compile(
        r#"
type Rect = { x: number, y: number, width: number, height: number }
type Sides = { top: number, right: number, bottom: number, left: number }
type Observed = { keyboardUndocked: Sides?, keyboard: Sides? }
type Keys = { guide: Rect?, occupancy: Rect?, docked: bool? }
type Box = { observations: Observed?, keyboard: Keys? }
fn describe(b: Box) -> string = match b.keyboard { case some(k) => match k.guide { case some(r) => `${r.x},${r.y},${r.width},${r.height}`, case none => "none" }, case none => "absent" }
fn overlap(b: Box) -> string = match b.observations { case some(o) => match o.keyboardUndocked { case some(i) => `${i.top},${i.right},${i.bottom},${i.left}`, case none => "none" }, case none => "absent" }
fn depth(b: Box) -> number = match b.keyboard { case some(k) => match k.occupancy { case some(r) => r.height, case none => -1 }, case none => -2 }
fn docking(b: Box) -> string = match b.keyboard { case some(k) => match k.docked { case some(d) => (d ? "docked" : "free"), case none => "unknown" }, case none => "absent" }
routes nav
  home "/"
component App
  resource card = exactGeometry("card") as shape Box
  view
    main width="100%" height="100%" viewport-fit="cover" interactive-widget="overlays-content"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}` position="absolute" inset=0 testId="owner"
          column id="card" position="absolute" top=50 left=20 width=100 height=80
          text `${describe(card)} ${overlap(card)} ${depth(card)}` testId="result"
          text docking(card) testId="docking"
"#,
    );
    let sample = sample_at(390., 844.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let owner = mounted(&mut engine, &scene, "owner");
    let measured = |keyboard_kind, keyboard_frame| NativeBand {
        available: 1,
        keyboard_kind,
        keyboard_frame,
        ..Default::default()
    };
    let window = measured(3, [60., 100., 90., 70.]);
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &[window]),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(
        node_text(&mut engine, &scene, "result"),
        "60,100,90,70 0,60,30,0 0"
    );
    let report = OwnerSample {
        width: 280.,
        height: 180.,
        cover: 1,
        safe_area: SafeAreaInsets::default(),
    };
    let send = |engine: &mut CoreEngine, band, depth| {
        engine.update_controller_chain(
            owner,
            report,
            Some(depth),
            [0.; 2],
            Default::default(),
            &[band],
        )
    };
    for (kind, rect, depth, expected) in [
        (0, [0.; 4], 0., "none none 0"),
        (1, [0.; 4], 0., "20,130,100,0 0,0,0,0 0"),
        (
            3,
            [-10.5, 40., 80., 40.],
            0.,
            "-10.5,40,80,40 30,0,0,49.5 0",
        ),
        (3, [20., 70., 100., 40.], 0., "20,70,100,40 0,0,0,0 0"),
        (3, [40., 80., 30., 60.], 0., "40,80,30,60 0,0,50,0 0"),
        (2, [-5., 205., 390., 250.], 0., "-5,205,390,250 0,0,0,0 0"),
        (3, [130., 50., 40., 20.], 0., "130,50,40,20 0,0,0,0 0"),
        (
            2,
            [-5., 100., 390., 250.],
            80.,
            "-5,100,390,250 0,0,30,0 80",
        ),
        (1, [0.; 4], 0., "20,130,100,0 0,0,0,0 0"),
    ] {
        let band = measured(kind, rect);
        assert_eq!(send(&mut engine, band, depth), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "result"), expected);
        assert_eq!(
            node_text(&mut engine, &scene, "docking"),
            if kind == 2 { "docked" } else { "free" }
        );
        assert_eq!(send(&mut engine, band, depth), Verdict::Idle);
    }
    for bad in [
        measured(4, [0.; 4]),
        measured(1, [1.; 4]),
        measured(3, [0., 0., -1., 40.]),
        measured(2, [f32::NAN, 0., 80., 20.]),
    ] {
        assert_eq!(send(&mut engine, bad, 0.), Verdict::AppRefused);
    }
    assert_eq!(send(&mut engine, measured(1, [0.; 4]), 0.), Verdict::Idle);
}

#[test]
fn geometry_keyboard_tracking_is_measured_independently_of_frame_and_depth() {
    use exact_core_plan::NativeBand;
    let plan = compile(
        r#"
type Edges = { top: bool, right: bool, bottom: bool, left: bool }
type Tracking = { near: Edges?, away: Edges? }
type Box = { keyboard: Tracking?, generation: number }
fn flags(e: Edges?) -> string = match e { case some(v) => `${v.top ? "T" : "-"}${v.right ? "R" : "-"}${v.bottom ? "B" : "-"}${v.left ? "L" : "-"}`, case none => "none" }
fn describe(b: Box) -> string = match b.keyboard { case some(k) => `${flags(k.near)} ${flags(k.away)}`, case none => "absent" }
component App
  resource card = exactGeometry("card") as shape Box
  view
    main viewport-fit="cover" width="100%" height="100%"
      column id="card" width=100 height=80
      text describe(card) testId="result"
      text `${card.generation}` testId="generation"
"#,
    );
    let sample = sample_at(390., 844.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut band = NativeBand {
        available: 1,
        keyboard_kind: 1,
        ..Default::default()
    };
    let mut last = String::new();
    for (tracking, near, away, expected) in [
        (0, 0, 0, "none none"),
        (1, 0, 0, "---- ----"),
        (1, 4, 1, "--B- T---"),
        (1, 10, 5, "-R-L T-B-"),
        (1, 9, 2, "T--L -R--"),
        (0, 0, 0, "none none"),
    ] {
        band.keyboard_tracking = tracking;
        band.keyboard_near = near;
        band.keyboard_away = away;
        assert_eq!(
            engine.resize_placed_chain(sample, 0., &[band]),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "result"), expected);
        let generation = node_text(&mut engine, &scene, "generation");
        assert_ne!(generation, last);
        last = generation;
        assert_eq!(
            engine.resize_placed_chain(sample, 0., &[band]),
            Verdict::Idle
        );
    }
    // Only the edge states are requested. Moving the guide alone must leave
    // the answer and its generation unchanged.
    band.keyboard_kind = 3;
    band.keyboard_frame = [50., 90., 200., 100.];
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &[band]),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "generation"), last);
    assert!(!NativeBand::valid_chain(&[NativeBand {
        available: 1,
        keyboard_tracking: 1,
        ..Default::default()
    }]));
    for (present, near, away) in [(0, 1, 0), (0, 0, 2), (2, 0, 0), (1, 16, 0), (1, 0, 128)] {
        band.keyboard_tracking = present;
        band.keyboard_near = near;
        band.keyboard_away = away;
        assert_eq!(
            engine.resize_placed_chain(sample, 0., &[band]),
            Verdict::AppRefused
        );
    }
}

#[test]
fn geometry_bar_tracks_the_adjoining_controller_even_inside_a_narrow_reader() {
    use exact_core_plan::NativeBand;
    let plan = compile(
        r#"
type Insets = { top: number, right: number, bottom: number, left: number }
type Observed = { bar: Insets? }
type Box = { observations: Observed?, generation: number }
fn describe(b: Box) -> string = match b.observations { case some(o) => match o.bar { case some(v) => `${v.top} ${v.right} ${v.bottom} ${v.left}`, case none => "none" }, case none => "absent" }
component App
  resource card = exactGeometry("card") as shape Box
  view
    main viewport-fit="cover" width="100%" height="100%"
      column id="card" position="absolute" top=100 left=126 width=32 height=32
      text describe(card) testId="result"
      text `${card.generation}` testId="generation"
"#,
    );
    let sample = sample_at(390., 844.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut band = NativeBand {
        available: 1,
        ..Default::default()
    };
    let mut last = String::new();
    for (side, width, expected) in [
        (0, 0., "none"),
        (1, 0., "0 0 0 0"),
        (2, 84.5, "0 0 0 84.5"),
        (3, 84.5, "0 84.5 0 0"),
        (3, 72., "0 72 0 0"),
        (1, 0., "0 0 0 0"),
        (0, 0., "none"),
    ] {
        band.bar_side = side;
        band.bar_width = width;
        assert_eq!(
            engine.resize_placed_chain(sample, 0., &[band]),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "result"), expected);
        let generation = node_text(&mut engine, &scene, "generation");
        assert_ne!(generation, last);
        last = generation;
        assert_eq!(
            engine.resize_placed_chain(sample, 0., &[band]),
            Verdict::Idle
        );
    }
    for (side, width) in [
        (0, 1.),
        (1, 1.),
        (2, 0.),
        (3, -1.),
        (4, 1.),
        (2, f32::NAN),
        (3, f32::INFINITY),
    ] {
        band.bar_side = side;
        band.bar_width = width;
        assert!(!NativeBand::valid_chain(&[band]));
    }
    band.bar_side = 2;
    band.bar_width = 80.;
    assert!(!NativeBand::valid_chain(&[band, band]));
    band.available = 0;
    assert!(!NativeBand::valid_chain(&[band]));
}

#[test]
fn logical_bar_lengths_follow_the_readers_direction_through_scroll_and_clear_on_hide() {
    use exact_core_plan::NativeBand;
    let plan = compile(
        r#"
routes nav
  home "/"
    detail "/detail" modal detents="large"
component App
  state reverse = true
  action flip
    reverse = !reverse
  view
    main navigationKey=`${top(nav).id}` width="100%" height="100%"
      for e in stack(nav) key=e.id
        if e.name == "home"
          column navigationKey=`${e.id}` position="absolute" inset=0
            column testId="outside" width="calc(1px + var(--exact-bar-inset-end, 123px))" height=21
        else
          column navigationKey=`${e.id}` position="absolute" inset=0 testId="detail"
            scroll height=400 width=320
              column direction=(reverse ? "rtl" : "ltr") width=300
                column testId="rtl" width="calc(1px + var(--exact-bar-inset-start, 123px))" height="calc(2px + var(--exact-bar-inset-end, 123px))"
                column testId="ltr" direction="ltr" width="calc(1px + var(--exact-bar-inset-start, 123px))" height="calc(2px + var(--exact-bar-inset-end, 123px))"
            button testId="flip" press=flip "Reverse"
"#,
    );
    let sample = sample_at(800., 900.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/detail").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let detail = mounted(&mut engine, &scene, "detail");
    let report = OwnerSample {
        width: 420.,
        height: 640.,
        cover: 0,
        safe_area: SafeAreaInsets {
            left: 21.,
            right: 44.,
            ..Default::default()
        },
    };
    for (side, width, left, right) in [(3, 69., 0., 69.), (2, 84.5, 84.5, 0.), (1, 0., 0., 0.)] {
        let band = NativeBand {
            available: 1,
            bar_side: side,
            bar_width: width,
            ..Default::default()
        };
        let update = |engine: &mut CoreEngine| {
            engine.update_controller_chain(
                detail,
                report,
                None,
                [0.; 2],
                Default::default(),
                &[band],
            )
        };
        assert_eq!(update(&mut engine), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        for (id, start, end) in [("rtl", right, left), ("ltr", left, right)] {
            let (_, _, w, h) = node_frame(&mut engine, &scene, id);
            assert_eq!((w, h), (start + 1., end + 2.), "{id}");
        }
        assert_eq!(node_frame(&mut engine, &scene, "outside").2, 1.);
        assert_eq!(update(&mut engine), Verdict::Idle);
        if side == 3 {
            let node = node_id(&mut engine, "flip");
            for expected in [(1., 71.), (70., 2.)] {
                engine.post(exact_engine_api::Event::Press { node });
                assert_eq!(engine.run(), Verdict::Accepted);
                sync_snapshot(&mut engine, &mut scene);
                let (_, _, w, h) = node_frame(&mut engine, &scene, "rtl");
                assert_eq!((w, h), expected);
                let (_, _, w, h) = node_frame(&mut engine, &scene, "ltr");
                assert_eq!((w, h), (1., 71.));
            }
        }
    }
}
