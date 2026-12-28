use super::*;

#[cfg(exact_android_canvas)]
#[test]
fn sheet_footer_follows_the_canvas_and_releases_its_height_on_close() {
    let bytes = compile_plan(
        r##"component App:
  view:
    column(height="100%", testId="page"):
      button("Open", commandfor="sheet", command="show-modal", testId="open")
      dialog(id="sheet", background-color="#203040", width="100%", height="100%", navigationDetent="95%", navigationGrabber="hidden"):
        column(height="100%", width="100%"):
          text("Fixed header", padding=16)
          scroll(flex=1, min-height=0, overflow-y="auto", testId="list"):
            column(height=1400)
          button("Close footer", commandfor="sheet", command="close", height=60, testId="close")
"##,
    );
    let mut session = Session::boot(
        &bytes,
        1,
        viewport(),
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut scene = Mirror::default();
    pump_all(&mut session, &mut scene);
    let open = scene.by_test_id("open").unwrap();
    assert!(session.press(scene.revision, open, scene.nodes[&open].generation, 1));
    pump_all(&mut session, &mut scene);
    let sheet = scene.dialogs.as_ref().unwrap().open_stack[0];
    let generation = scene.nodes[&sheet].generation;
    let list = scene.any_by_test_id("list")[0];
    let close = scene.any_by_test_id("close")[0];
    let page = scene.any_by_test_id("page")[0];
    for height in [801.75, 420., 760.] {
        session.resize_sheet(sheet, generation, viewport().width, height);
        pump_all(&mut session, &mut scene);
        let [_, top, _, h] = scene.nodes[&close].frame;
        let [_, y, _, visible] = scene.nodes[&list].frame;
        assert_eq!(scene.nodes[&sheet].background, 0xff203040);
        assert_eq!(top + h, height);
        assert_eq!(h, 60.);
        assert_eq!(y + visible, top);
        assert_eq!(scene.nodes[&page].frame[3], viewport().height);
        session.resize_sheet(sheet, generation, viewport().width, height);
        session.resize_sheet(sheet, generation + 1, viewport().width, 100.);
        assert!(session.take_delta().is_none());
    }
    assert!(session.press(scene.revision, close, scene.nodes[&close].generation, 2));
    pump_all(&mut session, &mut scene);
    assert_eq!(scene.nodes[&sheet].frame[3], viewport().height);
    session.resize_sheet(sheet, generation, viewport().width, 100.);
    assert!(session.take_delta().is_none());
}

#[test]
fn default_sheet_and_its_content_follow_the_window_width() {
    let bytes = compile_plan(
        r#"
component App:
  view:
    column(padding=20, gap=12):
      button("Open a sheet", commandfor="sheet", command="show-modal", testId="open")
      dialog(id="sheet"):
        column(padding=20, gap=12, testId="body"):
          text("A dialog")
          button("Close", commandfor="sheet", command="close", testId="close")
      dialog(id="fixed", width=240, testId="fixed"):
        text("Fixed")
      dialog(id="limited", max-width=420, testId="limited"):
        text("Limited")
"#,
    );
    let mut session = Session::boot(
        &bytes,
        1,
        viewport(),
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut mirror = Mirror::default();
    pump_all(&mut session, &mut mirror);
    let open = mirror.by_test_id("open").unwrap();
    assert!(session.press(mirror.revision, open, mirror.nodes[&open].generation, 1));
    pump_all(&mut session, &mut mirror);
    let tail = mirror.dialogs.as_ref().unwrap();
    let row = tail.dialogs.iter().find(|row| row.open).unwrap();
    assert_eq!((row.kind, row.closedby, row.grabber), (1, 1, 0));
    assert!(row.detents.is_empty());
    let sheet = row.node;
    let check = |scene: &Mirror, available: f32| {
        let frame = |id: &str| scene.nodes[&scene.any_by_test_id(id)[0]].frame;
        let [_, _, w, h] = scene.nodes[&sheet].frame;
        assert_eq!(w, available);
        assert!(h > 0. && h < viewport().height);
        assert_eq!(frame("body"), [0., 0., w, h]);
        assert_eq!(frame("close")[2], w - 40.);
        assert_eq!(frame("fixed")[2], 240.);
        assert_eq!(frame("limited")[2], available.min(420.));
    };
    check(&mirror, viewport().width);
    let wider = Viewport {
        width: 540.,
        ..viewport()
    };
    assert!(session.resize(wider, SafeAreaInsets::default(), 2));
    pump_all(&mut session, &mut mirror);
    check(&mirror, wider.width);
    assert!(session.dismiss_dialog(sheet, mirror.nodes[&sheet].generation, true, 3));
    pump_all(&mut session, &mut mirror);
    assert!(mirror.dialogs.as_ref().unwrap().open_stack.is_empty());
}
