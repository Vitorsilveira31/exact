use super::*;

#[test]
fn scroll_padding_credits_only_the_matching_window_edge() {
    for (top, credit) in [
        ("env(safe-area-inset-top)", 32.),
        ("calc(env(safe-area-inset-top) + 8px)", 32.),
        ("calc(env(safe-area-inset-top) - 8px)", 24.),
        ("env(safe-area-inset-bottom)", 0.),
        ("32px", 0.),
    ] {
        let plan = compile(&r#"
component App
  view
    main viewport-fit="cover" width="100%" height="100%" testId="root"
      scroll height="100%" testId="port" padding-top="VALUE" padding-right="env(safe-area-inset-right)" padding-bottom="env(safe-area-inset-bottom)" padding-left=12
        column height=1200
"#.replace("VALUE",top));
        let mut sample = sample_at(402., 874.);
        sample.safe_area.top = 32.;
        sample.safe_area.right = 17.;
        sample.safe_area.bottom = 32.;
        sample.safe_area.left = 12.;
        let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(engine.resize_with_sample(sample), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        let port = node_id(&mut engine, "port");
        let root = node_id(&mut engine, "root");
        let revision = scene.header.revision;
        assert!(engine.scroll_padding(revision, root).is_none());
        assert!(engine.scroll_padding(revision + 1, port).is_none());
        let read = engine.scroll_padding(revision, port).unwrap();
        assert_eq!(
            [read.top, read.right, read.bottom, read.left],
            [credit, 17., 32., 0.],
            "{top}"
        );
    }
}

#[test]
fn scroll_padding_uses_the_settled_port_and_its_own_controller() {
    let plan = compile(
        r#"
routes nav
  home "/"
component App
  view
    main viewport-fit="cover" width="100%" height="100%"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}` position="absolute" inset=0 testId="owner"
          scroll width="100%" height=220 margin-top=12 testId="port" box-sizing="border-box" padding-top="max(16px, var(--exact-safe-area-inset-top, 0px))" padding-left="min(20%, var(--exact-safe-area-inset-left, 0px))" padding-right="var(--exact-safe-area-inset-left, 0px)"
            column height=900 testId="row" padding-top="var(--exact-safe-area-inset-top, 0px)"
              column height=10 testId="inside"
"#,
    );
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let id = mounted(&mut engine, &scene, "owner");
    let port = node_id(&mut engine, "port");
    for (width, top, expected_left, expected_top) in [
        (200., 62., 40., 50.),
        (140., 22., 28., 10.),
        (360., 12., 60., 0.),
        (200., 62., 40., 50.),
    ] {
        let mut report = OwnerSample {
            width,
            height: 800.,
            cover: 1,
            ..Default::default()
        };
        report.safe_area.top = top;
        report.safe_area.left = 60.;
        report.safe_area.right = 60.;
        assert_eq!(
            engine.update_owner(id, Some(report)),
            Verdict::Accepted,
            "width {width}"
        );
        sync_snapshot(&mut engine, &mut scene);
        let row = node_frame(&mut engine, &scene, "row");
        assert_eq!(row.0, expected_left);
        assert_eq!(row.1, f32::max(16., expected_top));
        assert_eq!(node_frame(&mut engine, &scene, "inside").1, 0.);
        let paid = engine.scroll_padding(scene.header.revision, port).unwrap();
        assert_eq!(
            [paid.top, paid.right, paid.bottom, paid.left],
            [expected_top, 0., 0., expected_left]
        );
    }
    assert_eq!(engine.update_owner(id, None), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(
        engine.scroll_padding(scene.header.revision, port),
        Some(SafeAreaInsets::default())
    );
}

#[test]
fn scroll_padding_matches_math_edges_and_keyboard_without_cross_credit() {
    let plan = compile(
        r#"
component App
  view
    main viewport-fit="cover" interactive-widget="resizes-visual" width="100%" height="100%"
      scroll width="100%" height="100%" box-sizing="border-box" testId="port" padding-top="clamp(16px, env(safe-area-inset-top), 24px)" padding-left="max(32px, env(safe-area-inset-left))" padding-right="max(32px, env(safe-area-inset-left))" padding-bottom="max(var(--exact-safe-area-inset-bottom, 0px), var(--exact-keyboard-inset-bottom, 0px))"
        column height=1200 testId="row"
"#,
    );
    let mut sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let port = node_id(&mut engine, "port");
    sample.safe_area.top = 62.;
    sample.safe_area.left = 16.;
    sample.safe_area.right = 16.;
    sample.safe_area.bottom = 34.;
    for height in [0., 280., 0.] {
        sample.keyboard_height = height;
        assert_eq!(engine.resize_with_sample(sample), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        let paid = engine.scroll_padding(scene.header.revision, port).unwrap();
        assert_eq!(
            [paid.top, paid.right, paid.bottom, paid.left],
            [24., 0., height.max(34.), 16.]
        );
    }
}

#[test]
fn scroll_padding_rechecks_the_source_when_the_used_length_stays_equal() {
    let plan = compile(
        r#"
component App
  state paid = false
  action toggle
    paid = !paid
  view
    main viewport-fit="cover" width="100%" height="100%"
      scroll testId="port" width="100%" height=200 padding-top=(paid ? "max(16px, var(--exact-safe-area-inset-top, 0px))" : "max(16px, env(safe-area-inset-bottom))")
        column height=900 testId="content"
          button press=toggle testId="toggle"
            text "Change padding"
"#,
    );
    let mut sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    sample.safe_area.top = 32.;
    sample.safe_area.bottom = 32.;
    assert_eq!(engine.resize_with_sample(sample), Verdict::Accepted);
    let port = node_id(&mut engine, "port");
    for (i, expected) in [0., 32., 0., 32.].into_iter().enumerate() {
        let before = scene.header.revision;
        sync_snapshot(&mut engine, &mut scene);
        if i != 0 {
            assert_eq!(scene.header.revision, before);
        }
        assert_eq!(node_frame(&mut engine, &scene, "content").1, 32.);
        let measured = engine
            .scroll_clearance(scene.header.revision, port)
            .unwrap();
        assert_eq!(measured.padding.top, 32.);
        assert_eq!(measured.credit.top, expected);
        assert_eq!(
            engine
                .scroll_padding(scene.header.revision, port)
                .unwrap()
                .top,
            expected
        );
        let node = node_id(&mut engine, "toggle");
        engine.post(exact_engine_api::Event::Press { node });
        assert_eq!(engine.run(), Verdict::Accepted);
    }
}

// The document and controller keep their allocation. A route clears only the
// regions it retains, with the greater depth winning where two regions meet.
