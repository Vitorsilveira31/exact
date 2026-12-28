//! What an app reads of its window's chain of native views.
use super::*;

pub(crate) const CHAIN: &str = r#"
type Insets = { top: number, right: number, bottom: number, left: number }
type Rect = { x: number, y: number, width: number, height: number }
type ChainEntry = { number: number?, relation: string?, kinds: string[], frame: Rect?, insets: Insets? }
type Chain = { available: bool, generation: number, entries: ChainEntry[]? }
fn raw(e: ChainEntry) -> number = match e.insets { case some(i) => i.top, case none => -1 }
fn entriesOf(c: Chain) -> ChainEntry[] = match c.entries { case some(list) => list, case none => [] }
fn kindTop(c: Chain, kind: string) -> number = match entriesOf(c).filter(e => e.kinds.includes(kind)).at(0) { case some(e) => raw(e), case none => -2 }
fn relationTop(c: Chain, kind: string) -> number = match entriesOf(c).filter(e => match e.relation { case some(r) => r == kind, case none => false }).at(0) { case some(e) => raw(e), case none => -2 }
fn secondNumber(c: Chain) -> number = match entriesOf(c).at(1) { case some(e) => match e.number { case some(n) => n, case none => -1 }, case none => -2 }
fn firstY(c: Chain) -> number = match entriesOf(c).at(0) { case some(e) => match e.frame { case some(f) => f.y, case none => -1 }, case none => -2 }
fn firstTop(c: Chain) -> number = match c.entries { case some(es) => match es.at(0) { case some(e) => raw(e), case none => -2 }, case none => -3 }
routes nav
  home "/"
component App
  resource chain = exactNativeChain("target") as shape Chain
  view
    main width="100%" height="100%"
      for page in stack(nav) key=page.id
        column position="absolute" inset=0 testId="owner" navigationKey=`${page.id}`
          column id="target" position="absolute" top=60 height=12 width=20
          text `${chain.available} ${firstTop(chain)}` testId="answer"
          text `${chain.generation}` testId="epoch"
          text `${firstY(chain)} ${secondNumber(chain)} ${kindTop(chain, "navigation")} ${kindTop(chain, "column")} ${relationTop(chain, "window")} ${relationTop(chain, "presenter")}` testId="chain"
"#;

#[test]
fn native_chain_requires_an_actual_report() {
    let plan = compile(CHAIN);
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let owner = mounted(&mut engine, &scene, "owner");
    assert_eq!(node_text(&mut engine, &scene, "answer"), "false -3");
    let sample = OwnerSample {
        width: 402.,
        height: 874.,
        cover: 1,
        safe_area: insets(47.),
    };
    assert_eq!(engine.update_owner(owner, Some(sample)), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "false -3");
}

#[test]
fn native_chain_sheet_changes_and_withdrawal_are_atomic() {
    let plan = compile(CHAIN);
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let owner = mounted(&mut engine, &scene, "owner");
    let sample = OwnerSample {
        width: 320.,
        height: 400.,
        cover: 0,
        safe_area: insets(31.),
    };
    let mut geometry = exact_engine_api::SheetGeometry {
        pane: exact_engine_api::SegmentRect::new(0., 28., 320., 400.),
        session_safe: insets(74.),
        ..Default::default()
    };
    for top in [23., 42.] {
        geometry.presenter_safe = insets(top);
        assert_eq!(
            engine.update_sheet(owner, sample, geometry),
            Verdict::Accepted
        );
        // The AppKit worker prepares virtualized lists before taking the scene.
        engine.prepare_list_viewports().unwrap();
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "answer"), "true 31");
        assert_eq!(
            node_text(&mut engine, &scene, "chain"),
            format!("28 -1 -2 -2 31 {top}")
        );
        let pass = engine.viewport_layout_pass();
        assert_eq!(engine.update_sheet(owner, sample, geometry), Verdict::Idle);
        let mut bad = geometry;
        bad.presenter.x = f32::NAN;
        assert_eq!(engine.update_sheet(owner, sample, bad), Verdict::AppRefused);
        assert!(engine.take_revision().unwrap().is_none());
        assert_eq!(engine.viewport_layout_pass(), pass);
    }
    assert_eq!(engine.update_owner(owner, None), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "false -3");
}

#[test]
fn native_chain_tracks_raw_parents_without_reusing_layout_clearance() {
    use exact_core_plan::NativeBand;
    let plan = compile(CHAIN);
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let owner = mounted(&mut engine, &scene, "owner");
    let sample = OwnerSample {
        width: 402.,
        height: 874.,
        cover: 0,
        safe_area: insets(47.),
    };
    let first = NativeBand {
        frame: [3., 82.5, 402., 874.],
        insets: [106., 4., 34., 6.],
        available: 1,
        ..Default::default()
    };
    let mut chain = [
        first,
        NativeBand {
            kinds: 9,
            insets: [47., 0., 0., 0.],
            ..first
        },
        NativeBand {
            relation: 1,
            ..Default::default()
        },
        NativeBand {
            relation: 4,
            insets: [0.; 4],
            ..first
        },
    ];
    let mut epoch = 0;
    for (top, expected) in [(47., "82.5 2 47 47 0 -1"), (0., "82.5 2 0 0 0 -1")] {
        chain[1].insets[0] = top;
        assert_eq!(
            engine.update_controller_chain(
                owner,
                sample,
                None,
                [0.; 2],
                Default::default(),
                &chain
            ),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "answer"), "true 106");
        assert_eq!(node_text(&mut engine, &scene, "chain"), expected);
        let next = node_text(&mut engine, &scene, "epoch")
            .parse::<u64>()
            .unwrap();
        assert!(next > epoch);
        epoch = next;
        let pass = engine.viewport_layout_pass();
        assert_eq!(
            engine.update_controller_chain(
                owner,
                sample,
                None,
                [0.; 2],
                Default::default(),
                &chain
            ),
            Verdict::Idle
        );
        assert!(engine.take_revision().unwrap().is_none());
        assert_eq!(engine.viewport_layout_pass(), pass);
    }
    let stale = ContentOwnerId {
        generation: owner.generation + 1,
        ..owner
    };
    assert_eq!(
        engine.update_controller_chain(stale, sample, None, [0.; 2], Default::default(), &[first]),
        Verdict::StaleGeneration
    );
    for bad in [
        NativeBand {
            relation: 4,
            ..first
        },
        NativeBand {
            frame: [f32::NAN; 4],
            ..first
        },
        NativeBand { kinds: 16, ..first },
    ] {
        assert_eq!(
            engine.update_controller_chain(
                owner,
                sample,
                None,
                [0.; 2],
                Default::default(),
                &[bad]
            ),
            Verdict::AppRefused
        );
    }
    assert!(engine.take_revision().unwrap().is_none());
    assert_eq!(engine.update_owner(owner, None), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "false -3");
}

#[test]
fn native_chain_reads_the_window_even_without_styles_and_follows_a_move() {
    let plan = compile(
        r#"
type Rect = { x: number, y: number, width: number, height: number }
type Insets = { top: number }
type ChainEntry = { relation: string?, frame: Rect?, insets: Insets? }
type Chain = { available: bool, entries: ChainEntry[]? }
fn entriesOf(c: Chain) -> ChainEntry[] = match c.entries { case some(list) => list, case none => [] }
fn top(c: Chain, kind: string) -> number = match entriesOf(c).filter(e => match e.relation { case some(r) => r == kind, case none => false }).at(0) { case some(e) => match e.insets { case some(i) => i.top, case none => -1 }, case none => -2 }
fn displayX(c: Chain) -> number = match entriesOf(c).filter(e => match e.relation { case some(r) => r == "screen", case none => false }).at(0) { case some(e) => match e.frame { case some(r) => r.x, case none => -1 }, case none => -2 }
component App
  resource chain = exactNativeChain("probe") as shape Chain
  view
    column id="probe"
      text `${top(chain, "session")} ${top(chain, "window")} ${top(chain, "window-content")} ${top(chain, "screen")} ${displayX(chain)}` testId="answer"
"#,
    );
    let viewport = sample_at(720., 620.).viewport();
    let mut engine = CoreEngine::new(&plan, 1, host(viewport)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let rect = SegmentRect::new(0., 0., 720., 620.);
    let mut frames = exact_engine_api::WindowFrames {
        session: rect,
        content: rect,
        display: SegmentRect::new(-100., 0., 1440., 900.),
        content_safe: insets(51.),
        page_zoom: 1.,
        ..Default::default()
    };
    for (x, screen, expected) in [
        (-100., Some(0.), "88 51 44 0 -100"),
        (-150., Some(0.), "88 51 44 0 -150"),
        (-150., Some(32.), "88 51 44 32 -150"),
        (-150., None, "88 51 44 -1 -1"),
    ] {
        frames.display.x = x;
        let extra = WindowInsets {
            content: Some(insets(44.)),
            screen: screen.map(insets),
            frames: Some(frames),
            ..Default::default()
        };
        assert_eq!(
            engine.resize_with_window_insets(viewport, insets(88.), extra),
            Verdict::Accepted
        );
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "answer"), expected);
        assert_eq!(
            engine.resize_with_window_insets(viewport, insets(88.), extra),
            Verdict::Idle
        );
    }
    frames.display.x = f32::INFINITY;
    let invalid = WindowInsets {
        frames: Some(frames),
        ..Default::default()
    };
    assert_eq!(
        engine.resize_with_window_insets(viewport, insets(88.), invalid),
        Verdict::AppRefused
    );
    assert!(engine.take_revision().unwrap().is_none());
    assert_eq!(
        engine.resize_with_window_insets(viewport, insets(88.), Default::default()),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "-2 -2 -2 -2 -2");
}

#[test]
fn native_chain_checks_the_entry_schema_before_the_first_host_report() {
    for (field, invalid) in [
        ("kinds: string[]", "kinds: number[]"),
        ("relation: string?", "relation: number?"),
        ("number: number?", "number: number"),
        ("frame: Rect?", "bounds: Rect?"),
    ] {
        let source = format!("{}\ncomponent App\n  resource chain = exactNativeChain(\"target\") as shape Chain\n  view\n    text `${{chain.available}}` id=\"target\"\n", CHAIN.split_once("fn raw").unwrap().0.replace(field, invalid));
        let plan = compile(&source);
        let error = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport()))
            .err()
            .expect("invalid entry");
        assert!(error.contains("resources.geometry-fields"), "{error}");
    }
}

#[test]
fn native_chain_document_precedes_open_and_yields_to_the_mounted_owner() {
    use exact_core_plan::NativeBand;
    let source = CHAIN.replace(
        "relationTop(chain, \"presenter\")",
        "relationTop(chain, \"root\")",
    );
    let plan = compile(&source);
    let mut sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    sample.safe_area = insets(13.);
    let view = NativeBand {
        frame: [0., 15., 402., 874.],
        insets: [13., 0., 0., 0.],
        available: 1,
        ..Default::default()
    };
    let mut document = [
        view,
        NativeBand {
            relation: 2,
            ..view
        },
        NativeBand {
            relation: 3,
            insets: [52., 0., 0., 0.],
            ..view
        },
        NativeBand {
            relation: 4,
            insets: [47., 0., 0., 0.],
            ..view
        },
    ];
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &document),
        Verdict::Accepted
    );
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "true 13");
    assert_eq!(node_text(&mut engine, &scene, "chain"), "15 -1 -2 -2 47 52");
    let pass = engine.viewport_layout_pass();
    document[2].insets[0] = 75.;
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &document),
        Verdict::Accepted
    );
    assert_eq!(engine.viewport_layout_pass(), pass);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "chain"), "15 -1 -2 -2 47 75");
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &document),
        Verdict::Idle
    );
    let mut bad = document;
    bad[2].frame[2] = f32::NAN;
    let wider = sample_at(450., 874.);
    assert_eq!(
        engine.resize_placed_chain(wider, 0., &bad),
        Verdict::AppRefused
    );
    assert_eq!(engine.viewport_sample().width, 402.);
    assert!(engine.take_revision().unwrap().is_none());
    let owner = mounted(&mut engine, &scene, "owner");
    let allocation = OwnerSample {
        width: 402.,
        height: 874.,
        cover: 1,
        safe_area: insets(27.),
    };
    let child = NativeBand {
        insets: [91., 0., 0., 0.],
        ..view
    };
    assert_eq!(
        engine.update_controller_chain(
            owner,
            allocation,
            None,
            [0.; 2],
            Default::default(),
            &[child]
        ),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "true 91");
    let epoch = node_text(&mut engine, &scene, "epoch");
    document[2].insets[0] = 81.;
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &document),
        Verdict::Accepted
    );
    assert!(engine.take_revision().unwrap().is_none());
    assert_eq!(node_text(&mut engine, &scene, "epoch"), epoch);
    assert_eq!(engine.update_owner(owner, None), Verdict::Accepted);
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "chain"), "15 -1 -2 -2 47 81");
    assert_eq!(
        engine.resize_placed_chain(sample, 0., &[]),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "answer"), "false -3");
}
