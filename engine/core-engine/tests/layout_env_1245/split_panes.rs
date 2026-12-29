use super::*;

const SPLIT_READ: &str = r#"
routes nav:
  home "/" split Shortcuts width=320 empty=Inbox:
    item "/item" Detail
    cover "/cover" fullscreen Cover
component App:
  view:
    main width="100%" height="100%":
      outlet
component Shortcuts:
  derive collapsed = splitCollapsed(nav, "home")
  action present:
    nav = push(nav, "/cover")
  view:
    column position="absolute" inset=0 testId="master":
      text (collapsed ? "List" : "Shortcuts") testId="layout"
      button "Present" press=present testId="present"
component Inbox:
  view:
    column position="absolute" inset=0 testId="empty":
      text "Inbox"
component Detail:
  view:
    column position="absolute" inset=0 testId="selected":
      text "Message"
component Cover:
  action dismiss:
    nav = back(nav)
  view:
    button "Dismiss" press=dismiss testId="dismiss"
"#;

fn split_reader(plan: &Plan, sample: ViewportSample) -> CoreEngine {
    let inputs = host(sample.viewport());
    let links = exact_core_link::development(plan, inputs.column, false);
    CoreEngine::selected(plan, 1, inputs, links).unwrap()
}

fn check_split(engine: &mut CoreEngine, scene: &Snapshot, width: f32, collapsed: bool) {
    if collapsed {
        assert_eq!(node_text(engine, scene, "layout"), "List");
        assert_eq!(node_frame(engine, scene, "master").2, width);
    } else {
        assert_eq!(node_text(engine, scene, "layout"), "Shortcuts");
        assert_eq!(node_frame(engine, scene, "master").2, 320.);
        assert_eq!(node_frame(engine, scene, "empty").2, width - 320.);
    }
}

#[test]
fn split_collapsed_reads_the_first_projection_and_the_same_resize_turn() {
    let landscape = sample_at(667., 375.);
    let mut compact = landscape;
    compact.preferences = 1 << 30;
    for threshold in ["", " minWidth=600"] {
        let source = SPLIT_READ.replace("width=320", &format!("width=320{threshold}"));
        let plan = contract::bake(compile(&source), ()).unwrap();
        let mut engine = split_reader(&plan, landscape);
        assert_eq!(engine.resize_with_sample(compact), Verdict::Accepted);
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let automatic = threshold.is_empty();
        check_split(&mut engine, &scene, 667., automatic);
        assert_eq!(engine.resize_with_sample(landscape), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        check_split(&mut engine, &scene, 667., false);
        press(&mut engine, &mut scene, "present");
        press(&mut engine, &mut scene, "dismiss");
        check_split(&mut engine, &scene, 667., false);
        for (sample, collapsed) in [
            (compact, automatic),
            (landscape, false),
            (sample_at(599., 375.), true),
            (sample_at(600., 375.), false),
            (sample_at(599.999, 375.), false),
        ] {
            assert!(matches!(
                engine.resize_with_sample(sample),
                Verdict::Accepted | Verdict::Idle
            ));
            sync_snapshot(&mut engine, &mut scene);
            check_split(&mut engine, &scene, sample.width.round(), collapsed);
            assert!(engine.take_revision().unwrap().is_none());
        }
    }
}

#[test]
fn split_collapsed_and_both_pane_widths_survive_a_refused_resize() {
    // Twelve lines of large type overflow layout only in the collapsed branch.
    let source = SPLIT_READ
        .replace(
            "component App:",
            r#"component App:
  derive oneColumn = splitCollapsed(nav, "home")"#,
        )
        .replace(
            "      outlet",
            r#"      text (oneColumn ? "abcdefghijkl" : "x") font-size=3000000
      outlet"#,
        );
    let plan = compile(&source);
    let wide = sample_at(667., 375.);
    let mut engine = split_reader(&plan, wide);
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let mut compact = wide;
    compact.preferences = 1 << 30;
    assert_eq!(engine.resize_with_sample(compact), Verdict::CommitRefused);
    assert!(engine.take_revision().unwrap().is_none());
    assert_eq!(
        engine.derive_by_name("oneColumn"),
        Some(&exact_plan::Value::Bool(false))
    );
    check_split(&mut engine, &scene, 667., false);
    // A width-only resize inherits the last committed trait in both readers.
    assert_eq!(
        engine.resize(sample_at(668., 375.).viewport()),
        Verdict::Accepted
    );
    sync_snapshot(&mut engine, &mut scene);
    check_split(&mut engine, &scene, 668., false);
}

#[test]
fn split_collapsed_distinguishes_nested_rows_and_a_hidden_sidebar() {
    let source = SPLIT_READ
        .replace(
            "item \"/item\" Detail",
            "item \"/item\" split Detail width=300 minWidth=1000:\n      leaf \"/item/leaf\" Inbox",
        )
        .replace(
            "text \"Message\"",
            r#"text `${splitCollapsed(nav, "home")} ${splitCollapsed(nav, "item")}` testId="both""#,
        );
    let plan = compile(&source);
    let mut engine = split_reader(&plan, sample_at(667., 670.));
    engine.open("/item/leaf").unwrap();
    let mut scene = Snapshot::default();
    for (sample, text, width) in [
        (sample_at(667., 670.), "false true", 347.),
        (sample_at(1000., 670.), "false false", 300.),
        (duo_poses().0, "false false", 456.),
        (sample_at(599., 670.), "true true", 599.),
    ] {
        engine.resize_with_sample(sample);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_text(&mut engine, &scene, "both"), text);
        assert_eq!(node_frame(&mut engine, &scene, "selected").2, width);
    }
}

const HIDING: &str = r#"
routes nav:
  library "/" split Library width=320 minWidth=700 empty=Empty:
    article "/article" Article
component App:
  view:
    main width="100%" height="100%":
      outlet
component Library:
  action open:
    nav = push(nav, "/article")
  view:
    column position="absolute" inset=0 testId="library":
      button "Open" press=open testId="open"
      list virtualized=true height=400 estimated-item-height=50 testId="rows":
        for n in range(100) key=n:
          row height=50:
            text `${n}`
component Article:
  action reveal:
    showPane("library")
  action focus:
    hidePane("library")
  view:
    column position="absolute" inset=0 testId="article":
      text `${paneHidden(nav, "library")} ${splitCollapsed(nav, "library")}` testId="answers"
      button "Show" press=reveal testId="show"
      button "Hide" press=focus testId="hide"
      list virtualized=true height=400 estimated-item-height=50 testId="text":
        for n in range(100) key=n:
          row height=50:
            text `${n}`
component Empty:
  action offer:
    showPane("library")
  view:
    column position="absolute" inset=0 testId="empty":
      text `${paneHidden(nav, "library")} ${splitCollapsed(nav, "library")}` testId="library-is"
      button "Show the library" press=offer testId="offer"
"#;

/// Whoever hides the library, the article gets its place, and nothing else changes.
#[test]
fn a_hidden_pane_leaves_the_route_and_both_scroll_positions() {
    let plan = compile(HIDING);
    let wide = sample_at(1200., 800.);
    let mut engine = split_reader(&plan, wide);
    engine.open("/article").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    for (port, y) in [("rows", 700.), ("text", 900.)] {
        let node = node_id(&mut engine, port);
        let motion = exact_engine_api::ScrollMotion::Offset(y);
        engine.post(exact_engine_api::Event::Scroll {
            node,
            motion,
            position: None,
        });
        assert_eq!(engine.run(), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
    }
    let visits = |engine: &CoreEngine| engine.slot_by_name("nav").cloned();
    let before = visits(&engine);
    let check = |engine: &mut CoreEngine,
                 scene: &mut Snapshot,
                 answers: &str,
                 library: f32,
                 article: f32| {
        sync_snapshot(engine, scene);
        assert_eq!(node_text(engine, scene, "answers"), answers);
        assert_eq!(node_frame(engine, scene, "library").2, library);
        assert_eq!(node_frame(engine, scene, "article").2, article);
        let hidden = answers.starts_with("true");
        assert_eq!(engine.column_rects()[0].visible, !hidden || article == 600.);
        let page = node_id(engine, "library");
        assert_eq!(scene.inert(page), hidden || article == 600.);
        for (port, y) in [("rows", 700.), ("text", 900.)] {
            let node = node_id(engine, port);
            let position = engine.probe_window_position(node).unwrap();
            assert_eq!(position.offset, y, "{port} at {answers}");
        }
        assert_eq!(visits(engine), before);
    };
    check(&mut engine, &mut scene, "false false", 320., 880.);
    // The app, and then the system's own control for route 1.
    for app in [true, false] {
        if app {
            press(&mut engine, &mut scene, "hide");
        } else {
            assert_eq!(engine.set_split_width(1, 0), Verdict::Accepted);
        }
        check(&mut engine, &mut scene, "true false", 320., 1200.);
        if app {
            press(&mut engine, &mut scene, "show");
        } else {
            assert_eq!(engine.set_split_width(1, u32::MAX), Verdict::Accepted);
        }
        check(&mut engine, &mut scene, "false false", 320., 880.);
    }
    // The choice waits while the window has one column.
    press(&mut engine, &mut scene, "hide");
    check(&mut engine, &mut scene, "true false", 320., 1200.);
    engine.resize_with_sample(sample_at(600., 800.));
    check(&mut engine, &mut scene, "true true", 600., 600.);
    engine.resize_with_sample(wide);
    check(&mut engine, &mut scene, "true false", 320., 1200.);
    engine.resize_with_sample(sample_at(600., 800.));
    press(&mut engine, &mut scene, "show");
    check(&mut engine, &mut scene, "false true", 600., 600.);
    engine.resize_with_sample(wide);
    check(&mut engine, &mut scene, "false false", 320., 880.);
}

/// With nothing open, the placeholder tells that the library is hidden, and shows it again. It
/// keeps up with the window while a narrow one covers it.
#[test]
fn a_placeholder_reads_the_choice_and_the_room() {
    let plan = compile(HIDING);
    let mut engine = split_reader(&plan, sample_at(1200., 800.));
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let check = |engine: &mut CoreEngine, scene: &mut Snapshot, library: &str, width: f32| {
        sync_snapshot(engine, scene);
        assert_eq!(node_text(engine, scene, "library-is"), library);
        assert_eq!(node_frame(engine, scene, "empty").2, width);
    };
    check(&mut engine, &mut scene, "false false", 880.);
    assert_eq!(engine.set_split_width(1, 0), Verdict::Accepted);
    check(&mut engine, &mut scene, "true false", 1200.);
    engine.resize_with_sample(sample_at(600., 800.));
    sync_snapshot(&mut engine, &mut scene);
    assert_eq!(node_text(&mut engine, &scene, "library-is"), "true true");
    engine.resize_with_sample(sample_at(1200., 800.));
    check(&mut engine, &mut scene, "true false", 1200.);
    press(&mut engine, &mut scene, "offer");
    check(&mut engine, &mut scene, "false false", 880.);
}

/// The page of a list and the person each hide it, and neither answers for the other. An app that
/// names one of its lists lets the person hide the others too.
#[test]
fn a_pane_is_in_view_while_neither_its_page_nor_the_person_hides_it() {
    let plan = compile(
        r#"
routes nav:
  tab library "/" split width=320 minWidth=700:
    article "/article"
  tab archive "/archive" split width=300 minWidth=700:
    item "/item"
component App:
  state closed = false
  action turn:
    closed = !closed
  action other:
    nav = select(nav, "archive")
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      button "Turn" press=turn testId="turn"
      button "Other" press=other testId="other"
      text (paneHidden(nav, "library") ? "hidden" : "shown") testId="answer"
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationSplit=(e.name != "library" ? "" : closed ? "collapsed" : "280") position="absolute" inset=0:
          text e.name
"#,
    );
    let mut engine = split_reader(&plan, sample_at(1200., 800.));
    engine.open("/article").unwrap();
    let mut scene = Snapshot::default();
    let mut check = |engine: &mut CoreEngine, answer: &str, columns: &[(u32, bool)]| {
        sync_snapshot(engine, &mut scene);
        let rects = engine.column_rects();
        let found: Vec<_> = rects.iter().map(|c| (c.width_px, c.visible)).collect();
        assert_eq!(found, columns);
        assert_eq!(node_text(engine, &scene, "answer"), answer);
    };
    check(&mut engine, "shown", &[(280, true), (920, true)]);
    assert_eq!(engine.set_split_width(1, 0), Verdict::Accepted);
    check(&mut engine, "hidden", &[(280, false), (1200, true)]);
    let press = |engine: &mut CoreEngine, name| {
        let node = node_id(engine, name);
        engine.post(exact_engine_api::Event::Press { node });
        assert_eq!(engine.run(), Verdict::Accepted);
    };
    press(&mut engine, "turn");
    check(&mut engine, "hidden", &[(1200, true)]);
    assert_eq!(engine.set_split_width(1, u32::MAX), Verdict::Accepted);
    check(&mut engine, "shown", &[(1200, true)]);
    press(&mut engine, "turn");
    check(&mut engine, "shown", &[(280, true), (920, true)]);

    press(&mut engine, "other");
    check(&mut engine, "shown", &[(300, true), (900, true)]);
    let archive = 1 + plan.route_splits[1].route.0;
    assert_eq!(engine.set_split_width(archive, 0), Verdict::Accepted);
    check(&mut engine, "shown", &[(300, false), (1200, true)]);
}
