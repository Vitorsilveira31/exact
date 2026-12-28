use super::*;

#[test]
fn native_panes_default_to_automatic_and_can_return_to_authored_layout() {
    for (options, native) in [
        ("", true),
        (r#"data-safe-area-adjustment="automatic""#, true),
        (r#"data-pane-layout="automatic""#, true),
        (
            r#"data-pane-layout="automatic 25% 33% 45% / 20% 40% 50%""#,
            true,
        ),
        (
            r#"data-pane-layout="automatic 40% 33% 45% / 20% 40% 50%""#,
            false,
        ),
        (r#"data-pane-layout="split fit""#, true),
        (r#"data-pane-layout="overlay horizontal""#, true),
        (r#"data-pane-layout="overlay bottom trailing""#, true),
        (r#"data-pane-layout="overlay top right""#, false),
        (r#"data-pane-layout="css""#, false),
        (r#"data-pane-layout="unsupported""#, false),
    ] {
        let source = r#"
routes nav:
  home "/"
component App:
  view:
    main navigationKey=`${top(nav).id}` viewport-fit="auto":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          column hatch="arranged-panes" OPTIONS testId="pair":
            scroll flex=1 min-height=0:
              text "First"
            scroll flex=1 min-height=0:
              text "Second"
"#;
        let plan = compile(&source.replace("OPTIONS", options));
        let mut e = CoreEngine::new(&plan, 1, host(sample_at(951., 669.).viewport())).unwrap();
        e.open("/").unwrap();
        let mut s = Snapshot::default();
        sync_snapshot(&mut e, &mut s);
        let binding = s.row::<exact_scene::NativeViewData>(node_id(&mut e, "pair"));
        assert_eq!(binding.is_some(), native, "{options:?}");
    }
}

#[test]
fn measured_pane_starts_in_its_own_controller_below_a_toolbar() {
    for root in ["image", "button", "scroll", "column"] {
        measured_pair(root, "split");
    }
    for layout in ["vertical-fit", "split fit"] {
        measured_pair("column", layout);
    }
}

fn measured_pair(root: &str, layout: &str) {
    let plan = compile(
        &r#"
routes nav:
  home "/"
component App:
  action goBack:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="goBack" viewport-fit="cover" interactive-widget="resizes-visual" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0 padding-left=24:
          column height=138
          column hatch="arranged-panes" data-pane-layout="LAYOUT" testId="pair" flex=1 min-height=0 display="flex" flex-direction="row":
            scroll testId="pane" flex=1 min-width=0:
              text "First"
            ROOT testId="peer" position="absolute" top=0 left=0 width=464 height=531 box-sizing="border-box" aria-label="Second"
"#.replace("ROOT", root).replace("LAYOUT", layout),
    );
    let window = sample_at(951., 669.);
    let mut e = CoreEngine::new(&plan, 1, host(window.viewport())).unwrap();
    e.open("/").unwrap();
    let mut s = Snapshot::default();
    sync_snapshot(&mut e, &mut s);
    let pane = mounted(&mut e, &s, "pane");
    let before = node_frame(&mut e, &s, "pane");
    let report = OwnerSample {
        width: 464.,
        height: 531.,
        cover: 1,
        safe_area: SafeAreaInsets {
            left: 16.,
            bottom: 34.,
            ..Default::default()
        },
    };
    if layout != "split" || matches!(root, "image" | "button") {
        assert!(
            s.row::<exact_scene::NativeViewData>(node_id(&mut e, "pair"))
                .is_none(),
            "{root} {layout}"
        );
        assert_eq!(
            e.update_owner(pane, Some(report)),
            Verdict::AppRefused,
            "{root} {layout}"
        );
        return;
    }
    for (overlap, expected) in [
        (0., Verdict::Accepted),
        (264., Verdict::Idle),
        (0., Verdict::Idle),
    ] {
        assert_eq!(
            e.update_owner_with_keyboard(pane, Some(report), overlap),
            expected
        );
        sync_snapshot(&mut e, &mut s);
        assert_eq!(node_frame(&mut e, &s, "pair"), (24., 138., 927., 531.));
        assert_eq!(node_frame(&mut e, &s, "pane"), (0., 0., 464., 531.));
        assert_eq!(e.local_safe_area(pane).unwrap().bottom, 34.);
        let terms = e.scroll_terms(s.header.revision, pane.node).unwrap();
        assert_eq!(terms.keyboard.bottom, overlap);
    }
    assert_eq!(e.update_owner(pane, None), Verdict::Accepted);
    sync_snapshot(&mut e, &mut s);
    assert_eq!(node_frame(&mut e, &s, "pane"), before);

    // The solver can reuse the peer's entire box when only its owner changes.
    let peer = mounted(&mut e, &s, "peer");
    let authored = (-24., -138., 464., 531.);
    assert_eq!(node_frame(&mut e, &s, "peer"), authored);
    for (sample, frame) in [(Some(report), (0., 0., 464., 531.)), (None, authored)] {
        assert_eq!(e.update_owner(peer, sample), Verdict::Accepted);
        sync_snapshot(&mut e, &mut s);
        assert_eq!(node_frame(&mut e, &s, "peer"), frame);
    }
}

#[test]
fn duo_fitted_pane_measures_content_independently_of_the_allocation() {
    let (mut e, mut s) = panes();
    let mut viewport = sample_at(466., 678.);
    viewport.preferences = 1 << 31;
    assert_eq!(e.resize_with_sample(viewport), Verdict::Accepted);
    e.open("/safe-areas/panes").unwrap();
    sync_snapshot(&mut e, &mut s);
    let container = node_id(&mut e, "panes-arrangement");
    let payload = &s.row::<exact_scene::NativeViewData>(container).unwrap().1;
    assert!(payload.contains(r#""pane-layout":"vertical-fit""#));
    let pane = mounted(&mut e, &s, "panes-bottom");
    // Start with an equal split, then resize the child before UIKit can
    // report its next allocation. Only the content should constrain the fit.
    for (press, requested, allocated) in [
        (false, 200, 339.),
        (false, 200, 234.),
        (true, 250, 234.),
        (false, 250, 284.),
        (true, 200, 284.),
        (false, 200, 234.),
    ] {
        let report = OwnerSample {
            width: 466.,
            height: allocated,
            cover: 1,
            safe_area: SafeAreaInsets {
                right: 84.,
                bottom: 34.,
                ..Default::default()
            },
        };
        assert!(matches!(
            e.update_owner(pane, Some(report)),
            Verdict::Accepted | Verdict::Idle
        ));
        sync_snapshot(&mut e, &mut s);
        if press {
            let node = node_id(&mut e, &format!("panes-{requested}"));
            assert_eq!(
                e.post(exact_engine_api::Event::Press { node }),
                Verdict::Queued
            );
            assert_eq!(e.run(), Verdict::Accepted);
            sync_snapshot(&mut e, &mut s);
        }
        assert_eq!(node_frame(&mut e, &s, "panes-bottom").3, allocated);
        assert_eq!(
            node_frame(&mut e, &s, "panes-bottom-content"),
            (0., 0., 382., requested as f32)
        );
        assert_eq!(e.update_owner(pane, Some(report)), Verdict::Idle);
    }
}

#[test]
fn a_placed_pane_ignores_its_inline_offset_until_it_is_released() {
    for (direction, start) in [("ltr", 16.), ("rtl", 423.)] {
        let source = r#"
routes nav:
  home "/"
component App:
  action goBack:
    nav = back(nav)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="goBack" viewport-fit="cover" interactive-widget="resizes-visual" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` direction="DIRECTION" position="absolute" inset=0 padding-left=24:
          column height=138
          column hatch="arranged-panes" data-pane-layout="split" testId="pair" flex=1 min-height=0 display="flex" flex-direction="row":
            scroll flex=1 min-width=0:
              text "First"
            scroll testId="pane" position="absolute" top=0 inset-inline-start=40 width=464 height=531 box-sizing="border-box":
              text "Second"
"#;
        let plan = compile(&source.replace("DIRECTION", direction));
        let mut e = CoreEngine::new(&plan, 1, host(sample_at(951., 669.).viewport())).unwrap();
        e.open("/").unwrap();
        let mut s = Snapshot::default();
        sync_snapshot(&mut e, &mut s);
        let pane = mounted(&mut e, &s, "pane");
        let authored = (start, -138., 464., 531.);
        assert_eq!(node_frame(&mut e, &s, "pane"), authored, "{direction}");
        let owner = OwnerSample {
            width: 464.,
            height: 531.,
            cover: 1,
            safe_area: SafeAreaInsets::default(),
        };
        for (sample, frame) in [(Some(owner), (0., 0., 464., 531.)), (None, authored)] {
            assert_eq!(e.update_owner(pane, sample), Verdict::Accepted);
            sync_snapshot(&mut e, &mut s);
            assert_eq!(node_frame(&mut e, &s, "pane"), frame, "{direction}");
        }
    }
}

#[test]
fn a_pane_reads_its_place_and_the_guide_of_a_bar_from_the_mounted_view() {
    let plan = compile(
        r#"
type Insets = { top: number, right: number, bottom: number, left: number }
type Arrangement = { inFront: bool, axis: string? }
type Pane = { arrangement: Arrangement? }
type Guides = { barGuide: Insets? }
type Page = { observations: Guides? }
fn place(b: Pane) -> string = match b.arrangement { case some(a) => `${a.inFront} ${a.axis ?? "none"}`, case none => "no arrangement" }
fn bar(b: Page) -> string = match b.observations { case some(o) => match o.barGuide { case some(i) => `${i.top} ${i.right} ${i.bottom} ${i.left}`, case none => "no guide" }, case none => "missing" }
component App
  resource pane = exactGeometry("words") as shape Pane
  resource page = exactGeometry("page") as shape Page
  view
    column id="page" width=402 height=300 testId="page"
      column id="words" width=320 height=80 testId="words"
      text place(pane) testId="place"
      text bar(page) testId="bar"
"#,
    );
    let sample = sample_at(402., 874.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.resize_with_sample(sample);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let words = mounted(&mut engine, &scene, "words");
    let page = mounted(&mut engine, &scene, "page");
    let mut cursor = 0;
    let asked: Vec<_> = std::iter::from_fn(|| engine.next_view_geometry(&mut cursor)).collect();
    assert_eq!(asked, [(words, 1 << 6), (page, 1 << 7)]);
    let guide = |right, bottom, left| {
        Some(SafeAreaInsets {
            top: 60.,
            right,
            bottom,
            left,
        })
    };
    // In front of the other pane, beside it, above it, and shown alone.
    for (arrangement, bar, place, edges) in [
        (3, guide(0., 40., 318.), "true none", "60 0 40 318"),
        (5, guide(318., 40., 0.), "false horizontal", "60 318 40 0"),
        (9, guide(0., 0., 0.), "false vertical", "60 0 0 0"),
        (1, None, "false none", "no guide"),
        (0, None, "no arrangement", "no guide"),
    ] {
        for (id, bar, state) in [(words, None, arrangement), (page, bar, 0)] {
            let revision = scene.header.revision;
            let none = LayoutRegions::default;
            engine.update_view_geometry(revision, id, none(), None, bar, state);
            let again = engine.update_view_geometry(revision, id, none(), None, bar, state);
            assert_eq!(again, Verdict::Idle);
            sync_snapshot(&mut engine, &mut scene);
        }
        assert_eq!(node_text(&mut engine, &scene, "place"), place);
        assert_eq!(node_text(&mut engine, &scene, "bar"), edges);
    }
    // Only the view that asked for a reading takes it.
    let revision = scene.header.revision;
    let other =
        engine.update_view_geometry(revision, page, LayoutRegions::default(), None, None, 3);
    assert_eq!(other, Verdict::Idle);
}
