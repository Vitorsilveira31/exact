use super::*;

#[test]
fn reader_policy_and_height_follow_the_shown_frame() {
    use exact_scene::Target;
    let plan = contract::compile(
        "component App:\n  view:\n    iframe \"/message.html\" sandbox=\"\" width=240\n",
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let node = scene.tables().roots[0];
    let row = scene.item(node).unwrap().node;
    let target = Target::new(scene.header.revision, node, row.generation);
    let resource = engine.webview_policy(12, target).unwrap();
    assert_eq!(resource, 1);
    #[cfg(exact_native)]
    {
        assert!(engine.webview_source_matches(12, target, "/message.html"));
        assert!(!engine.webview_source_matches(12, target, "/old.html"));
    }
    assert_eq!(engine.webview_policy(13, target), None);
    for stale in [
        Target::new(target.revision, node, row.generation + 1),
        Target::new(0, node, row.generation),
    ] {
        assert_eq!(engine.webview_policy(12, stale), None);
        assert!(!engine.webview_size(12, stale, resource, 240., 600.));
    }
    assert!(!engine.webview_size(12, target, resource + 1, 240., 600.));
    assert!(!engine.webview_size(12, target, resource, 140., 600.));
    assert!(!engine.webview_size(12, target, resource, 240., f32::NAN));
    assert!(engine.take_revision().unwrap().is_none());
    for height in [410., 92.] {
        assert!(engine.webview_size(12, target, resource, 240., height));
        let shown = received(&mut engine, &mut scene);
        assert_eq!(scene.item(node).unwrap().node.height, height);
        assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    }
}

/// A document has a height. Its frame keeps the width of an `iframe` and has no natural ratio.
#[test]
fn a_document_height_leaves_the_width_of_its_frame_alone() {
    let plan = contract::compile(
        r#"component App:
  view:
    column width=600 flex-shrink=0 align-items="flex-start":
      iframe "/message.html" sandbox="" max-height=240
      iframe "/message.html" sandbox="" border-width=10 border-style="solid"
      iframe "/message.html" sandbox="" width="100%" max-height=240
      iframe "/message.html" sandbox="" width=300 box-sizing="border-box" border-width=10 border-style="solid"
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let frames = scene
        .item(scene.tables().roots[0])
        .unwrap()
        .children
        .clone();
    let size = |scene: &Snapshot, node| {
        let row = scene.item(node).unwrap().node;
        (row.width, row.height)
    };
    // The host measures again whenever the frame changes, so a second report has to change nothing.
    for _ in 0..2 {
        for (&node, expected) in
            frames
                .iter()
                .zip([(300., 240.), (320., 500.), (600., 240.), (300., 500.)])
        {
            let row = scene.item(node).unwrap().node;
            let target = exact_scene::Target::new(scene.header.revision, node, row.generation);
            let resource = engine.webview_policy(12, target).unwrap();
            assert!(engine.webview_size(12, target, resource, row.width, 480.));
            if let Some(revision) = engine.take_revision().unwrap() {
                scene.apply(&revision).unwrap();
                assert_eq!(
                    engine.acknowledge(receipt(revision.header)),
                    Verdict::Accepted
                );
            }
            assert_eq!(size(&scene, node), expected);
        }
    }
}

#[cfg(feature = "document-reader")]
#[test]
fn seeded_reader_size_cannot_follow_a_replaced_source_at_the_same_width() {
    let plan = contract::compile(
        r#"component App:
  state message = "data:text/html,First"
  action replace:
    message = "data:text/html,Other"
  view:
    column width=240:
      button "Replace" press=replace
      iframe src=message sandbox="" width=240
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let row = scene.item(scene.tables().roots[0]).unwrap();
    let (button, node) = (row.children[0], row.children[1]);
    assert!(engine.webview_grant(button).is_none());
    let (before, resource, first) = engine.webview_grant(node).unwrap();
    assert_eq!(&*first, "data:text/html,First");
    assert_eq!(engine.post(Event::Press { node: button }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert!(!engine.webview_size_for_source(12, before, resource, &first, 240., 350.));
    // A source-only change can leave the painted revision untouched.
    if let Some(revision) = engine.take_revision().unwrap() {
        scene.apply(&revision).unwrap();
        assert_eq!(
            engine.acknowledge(receipt(revision.header)),
            Verdict::Accepted
        );
    }
    let (now, same, next) = engine.webview_grant(node).unwrap();
    assert_eq!(resource, same);
    assert_eq!(&*next, "data:text/html,Other");
    assert!(!engine.webview_size_for_source(12, now, resource, &first, 240., 350.));
    assert!(engine.webview_size_for_source(12, now, resource, &next, 240., 120.));
    let _ = received(&mut engine, &mut scene);
    assert_eq!(scene.item(node).unwrap().node.height, 120.);
}

#[cfg(feature = "document-reader")]
#[test]
fn seeded_reader_messages_require_the_live_source_and_fit_the_byte_limit() {
    let plan = contract::compile(
        r#"component App:
  state label = "Initial"
  action received(payload):
    label = payload
  view:
    column:
      text label
      iframe src="/deck/index.html" sandbox="allow-scripts allow-same-origin" message=received width=240
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let root = scene.item(scene.tables().roots[0]).unwrap();
    let (label, page) = (root.children[0], root.children[1]);
    let (target, site, source) = engine.webview_grant(page).unwrap();
    let boundary = "é".repeat(2048);
    for (session, key, src, value) in [
        (13, site, &*source, "Session"),
        (12, site + 1, &*source, "Site"),
        (12, site, "/other/index.html", "Source"),
        (12, site, &*source, &format!("{boundary}x")),
    ] {
        engine
            .webview_message(session, target, key, src, value)
            .unwrap();
        assert!(
            engine.take_revision().unwrap().is_none(),
            "session {session}, site {key}, src {src}, {} bytes",
            value.len()
        );
    }
    engine
        .webview_message(12, target, site, &source, &boundary)
        .unwrap();
    let _ = received(&mut engine, &mut scene);
    assert_eq!(scene.row::<Text>(label).unwrap().1, boundary);
}

#[cfg(all(exact_native, exact_host_appkit, exact_document_commands))]
#[test]
fn commands_go_to_the_document_that_the_same_action_shows() {
    use exact_core_engine::{FrameCommand, HostCommand};
    let plan = contract::compile(
        r#"component App
  state shown = false
  state absent = "nothing"
  action open
    shown = true
    postMessage("one", "page")
    postMessage("two", "page")
    postMessage("lost", absent)
    reload("page", ignoreCache=true)
    openFind("page")
    openFind(absent)
    postMessage("three", "page")
  action close
    shown = false
    postMessage("late", "page")
    reload("page")
  action hear(data: string)
    absent = data
  view
    column
      button "Open" press=open
      button "Close" press=close
      if shown
        iframe "data:text/html,Hello" id="page" sandbox="allow-scripts" message=hear
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let children = |scene: &Snapshot| {
        let row = scene.item(scene.tables().roots[0]).unwrap();
        row.children.to_vec()
    };
    let mut press = |button: usize| {
        let node = children(&scene)[button];
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        let shown = received(&mut engine, &mut scene);
        assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
        let commands = engine.take_acknowledged_host_commands(shown);
        (commands, children(&scene).get(2).copied())
    };
    let (commands, page) = press(0);
    let page = page.unwrap();
    let post = |text: &str| HostCommand::Frame(page, FrameCommand::Post(text.into()));
    let reload = HostCommand::Frame(page, FrameCommand::Reload);
    let find = HostCommand::Frame(page, FrameCommand::Find);
    assert_eq!(
        commands,
        [post("one"), post("two"), reload, find, post("three")]
    );
    assert_eq!(press(1), (vec![], None));
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_document_opens_at_a_place_and_reports_the_next() {
    use exact_engine_api::ShownInputs;
    use exact_scene::{NativeEvent, ScrollPosition};
    let plan = contract::compile(
        r#"component App
  state left = 0
  state top = 120
  action moved(x: number, y: number)
    left = x
    top = y
  view
    column
      iframe "data:text/html,Hello" sandbox="" scrollLeft=left scrollTop=top scroll=moved height=300
      iframe "data:text/html,Hello" sandbox="" height=300
      text `${left} ${top}`
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let row = scene.item(scene.tables().roots[0]).unwrap();
    let (page, plain, label) = (row.children[0], row.children[1], row.children[2]);
    let place = |scene: &Snapshot, node| scene.row::<ScrollPosition>(node).map(|(row, _)| *row);
    assert_eq!(
        place(&scene, page),
        Some(ScrollPosition::new(page, 3, 0., 120.))
    );
    assert_eq!(place(&scene, plain), None);
    for (node, value, verdict) in [
        (page, "0.5 640.25", Verdict::Accepted),
        (page, "640", Verdict::Dropped),
        (page, "NaN 1", Verdict::Dropped),
        (page, "", Verdict::Dropped),
        (plain, "0 10", Verdict::Dropped),
        (label, "0 10", Verdict::Dropped),
    ] {
        let generation = scene.item(node).unwrap().node.generation;
        let target = exact_scene::Target::new(scene.header.revision, node, generation);
        let event = Event::Native {
            target,
            kind: NativeEvent::DocumentScroll,
            request: 0,
            value: value.into(),
        };
        let identity = engine.shown_identity();
        let queued = engine.post_shown(identity, target.revision, generation, event);
        assert_eq!(queued, Verdict::Queued);
        assert_eq!(engine.run(), verdict, "{value}");
        if verdict == Verdict::Accepted {
            let shown = received(&mut engine, &mut scene);
            assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
        }
    }
    assert_eq!(scene.row::<Text>(label).unwrap().1, "0.5 640.25");
    assert_eq!(
        place(&scene, page),
        Some(ScrollPosition::new(page, 3, 0.5, 640.25))
    );
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn reader_link_reports_the_destination_without_navigating_the_app() {
    use exact_engine_api::ShownInputs;
    use exact_scene::NativeEvent;
    let plan = contract::compile(
        r#"component App
  state last = ""
  state message = "data:text/html,Hello"
  action replace
    message = "data:text/html,Other"
  action went(e: FrameNavigation)
    last = `${e.url}|${e.destination}|${e.navigationId}|${e.navigationType}|${e.loading}|${e.partitioned}`
    preventDefault()
    openURL(e.destination)
  view
    column
      iframe src=message sandbox="" navigate=went width="100%"
      text last
      button "Next" press=replace
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let row = scene.item(scene.tables().roots[0]).unwrap();
    let (page, label, button) = (row.children[0], row.children[1], row.children[2]);
    let (target, _, _) = engine.webview_grant(page).unwrap();
    let url = "https://example.com/mail?q=1#reply";
    let event = |target| Event::Native {
        target,
        kind: NativeEvent::Navigate,
        request: 7,
        value: url.into(),
    };
    let identity = engine.shown_identity();
    assert_eq!(
        engine.post_shown(identity, target.revision, target.generation, event(target)),
        Verdict::Queued
    );
    assert_eq!(engine.run(), Verdict::Accepted);
    let shown = received(&mut engine, &mut scene);
    assert_eq!(
        scene.row::<Text>(label).unwrap().1,
        format!("about:blank|{url}|7|push|false|false")
    );
    assert_eq!(engine.url(), "/");
    assert!(engine.take_host_commands().is_empty());
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    assert_eq!(
        engine.take_acknowledged_host_commands(shown),
        [exact_core_engine::HostCommand::OpenUrl(url.into())]
    );
    // The delegate still displays the first document while the next one awaits projection.
    let (target, _, _) = engine.webview_grant(page).unwrap();
    assert_eq!(engine.post(Event::Press { node: button }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(
        engine.post_shown(identity, target.revision, target.generation, event(target)),
        Verdict::Queued
    );
    assert_eq!(engine.run(), Verdict::Dropped);
    assert!(engine.take_host_commands().is_empty());
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_document_reports_its_lost_process_while_the_app_shows_it() {
    use exact_engine_api::ShownInputs;
    let plan = contract::compile(
        r#"component App
  state last = ""
  state chapter = "data:text/html,One"
  action next
    chapter = "data:text/html,Two"
  action lost(e: FrameNavigation)
    last = `${last}${e.url}|${e.destination}|${e.error}|${e.message}|${e.recovering}`
  view
    column
      iframe src=chapter sandbox="" navigateerror=lost height=300
      iframe "data:text/html,Other" sandbox="" height=300
      text last
      button "Next" press=next
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let row = scene.item(scene.tables().roots[0]).unwrap();
    let [page, other, label, button] = row.children[..] else {
        panic!("{:?}", row.children)
    };
    let ends = |engine: &mut exact_core_engine::CoreEngine, node| {
        let (target, _, _) = engine.webview_grant(node).unwrap();
        let event = Event::Native {
            target,
            kind: exact_scene::NativeEvent::Navigate,
            request: 0,
            value: "crashed".into(),
        };
        let identity = engine.shown_identity();
        let queued = engine.post_shown(identity, target.revision, target.generation, event);
        assert_eq!(queued, Verdict::Queued);
        engine.run()
    };
    assert_eq!(ends(&mut engine, other), Verdict::Dropped);
    assert_eq!(ends(&mut engine, page), Verdict::Accepted);
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let last = "about:blank||crashed|the document's process ended|false";
    assert_eq!(scene.row::<Text>(label).unwrap().1, last);
    // The app has the next chapter before the frame shows it.
    assert_eq!(engine.post(Event::Press { node: button }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(ends(&mut engine, page), Verdict::Dropped);
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_bar_over_a_document_changes_only_its_covered_edges() {
    use exact_scene::ScrollPolicy;
    let plan = contract::compile(
        r#"component App
  state bar = 80
  action collapse
    bar = bar == 80 ? 34 : 0
  view
    column
      iframe "data:text/html,Hello" sandbox="" scroll-padding-bottom=bar scroll-padding-top="10%" height=300
      iframe "data:text/html,Hello" sandbox="" scroll-padding-bottom=bar height=300
      iframe "data:text/html,Hello" sandbox="" height=300
      button "Collapse" press=collapse
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    let shown = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
    let row = scene.item(scene.tables().roots[0]).unwrap();
    let [first, second, plain, button] = row.children[..] else {
        panic!("{:?}", row.children)
    };
    let edges = |scene: &Snapshot, node| {
        let (row, _) = scene.row::<ScrollPolicy>(node)?;
        let edges = [
            row.content_top,
            row.content_right,
            row.content_bottom,
            row.content_left,
        ];
        Some((row.mode, edges))
    };
    let generation = scene.item(first).unwrap().node.generation;
    for (bar, next) in [(80., Some(())), (34., Some(())), (0., None)] {
        assert_eq!(edges(&scene, first), Some((0, [30., 0., bar, 0.])));
        let only = (bar != 0.).then_some((0, [0., 0., bar, 0.]));
        assert_eq!(edges(&scene, second), only);
        assert_eq!(edges(&scene, plain), None);
        assert_eq!(scene.item(first).unwrap().node.generation, generation);
        if next.is_some() {
            assert_eq!(engine.post(Event::Press { node: button }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            let shown = received(&mut engine, &mut scene);
            assert_eq!(engine.acknowledge(shown), Verdict::Accepted);
        }
    }
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_sheet_blocks_reader_links_but_not_process_loss() {
    use exact_engine_api::ShownInputs;
    use exact_scene::NativeEvent;
    let plan = contract::compile(
        r#"routes nav
  home "/"
    settings "/settings" modal
component App
  state last = ""
  action report(e: FrameNavigation)
    last = e.error
  view
    main navigationKey=`${top(nav).id}` navigationBack="back"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}`
          if e.name == "home"
            iframe "data:text/html,One" sandbox="" navigateerror=report navigate=report testId="page"
            iframe "data:text/html,Two" sandbox="" navigateerror=report inert=true testId="inert"
          else
            text last testId="label"
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 12, host(VIEWPORT)).unwrap();
    let mut scene = Snapshot::default();
    engine.open("/settings").unwrap();
    present(&mut engine, &mut scene);
    let [page, inert, label] = ["page", "inert", "label"].map(|id| find(&mut engine, id).unwrap());
    assert!(scene.inert(page) && !scene.authored_inert(page));
    assert!(scene.authored_inert(inert));
    for (node, request, value, expected) in [
        (page, 1, "https://example.org/", Verdict::Dropped),
        (inert, 0, "crashed", Verdict::Dropped),
        (page, 0, "crashed", Verdict::Accepted),
    ] {
        let (target, _, _) = engine.webview_grant(node).unwrap();
        let event = Event::Native {
            target,
            kind: NativeEvent::Navigate,
            request,
            value: value.into(),
        };
        let identity = engine.shown_identity();
        let queued = engine.post_shown(identity, target.revision, target.generation, event);
        assert_eq!(queued, Verdict::Queued);
        assert_eq!(engine.run(), expected, "{node} {value}");
    }
    let _ = received(&mut engine, &mut scene);
    assert_eq!(scene.row::<Text>(label).unwrap().1, "crashed");
}
