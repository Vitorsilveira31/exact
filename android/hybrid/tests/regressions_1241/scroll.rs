use super::*;

fn boot_scroll_listener(source: &str) -> (Session, Mirror) {
    let plan = contract::compile(source).unwrap().encode();
    let mut session = Session::boot(
        &plan,
        1,
        exact_engine_api::DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut mirror = Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    (session, mirror)
}

#[cfg(exact_native)]
#[test]
fn scroll_snap_runs_reach_android_before_the_rows_mount() {
    let source = r#"component App:
  state stop = false
  action toggle:
    stop = !stop
  view:
    column width=320 height=640:
      button "Toggle" press=toggle testId="toggle"
      list virtualized=true listStyle="none" estimated-item-height=100 width=240 height=200 scroll-snap-type="y mandatory" testId="list":
        for i in range(200) key=i:
          column width="100%" height=100 scroll-snap-align="start" STYLE:
            text `Row ${i}`
"#;
    for (style, always, y, height) in [
        (
            r#"scroll-snap-stop=(stop && i == 1 ? "always" : "normal")"#,
            1,
            100.,
            100.,
        ),
        ("scroll-margin-top=(stop && i == 1 ? 5 : 0)", 0, 95., 105.),
        (
            "scroll-margin-bottom=(stop && i == 1 ? 5 : 0)",
            0,
            100.,
            105.,
        ),
    ] {
        let (mut session, mut mirror) = boot_scroll_listener(&source.replace("STYLE", style));
        let list = mirror.by_test_id("list").unwrap();
        let toggle = mirror.by_test_id("toggle").unwrap();
        assert_eq!(mirror.nodes[&list].snap_port, Some((2, 1, [0.; 4])));
        assert_eq!(
            mirror.nodes[&list].snap_runs.as_deref(),
            Some("1 0 0 0 200 100")
        );
        assert!(session.press(mirror.revision, toggle, mirror.nodes[&toggle].generation, 1));
        assert!(
            !mirror
                .apply(&session.take_and_acknowledge_delta().unwrap())
                .whole
        );
        assert!(mirror
            .nodes
            .values()
            .any(|node| node.snap_area == Some((list, [0, 1], always, [0., y, 240., height]))));
        assert_eq!(mirror.nodes[&list].snap_runs, None);
    }
}

#[cfg(exact_native)]
#[test]
fn scroll_snap_targets_reach_android_through_a_row_and_follow_style_changes() {
    let source = r#"component App:
  state stage = 0
  action toggle:
    stage = stage + 1
  view:
    column padding=24:
      input autofocus=true aria-label="Search" testId="search"
      button "Toggle" press=toggle testId="toggle"
      scroll width=240 height=120 overflow-x="auto" overflow-y="hidden" scroll-snap-type=(stage == 2 ? "none" : "x mandatory") testId="rail":
        row width=720 flex-shrink=0:
          for label in ["One", "Two", "Three"] key=label:
            column width=240 height=120 flex-shrink=0 scroll-snap-align="start" scroll-snap-stop=(stage > 0 && label == "Two" ? "always" : "normal") testId=label:
              text label
"#;
    let (mut session, mut mirror) = boot_scroll_listener(source);
    let rail = mirror.by_test_id("rail").unwrap();
    let toggle = mirror.by_test_id("toggle").unwrap();
    let search = &mirror.nodes[&mirror.by_test_id("search").unwrap()];
    assert!(search.autofocus && search.snap_port.is_none());
    assert!(!mirror.nodes[&rail].autofocus);
    for at in 0..4 {
        if at > 0 {
            assert!(session.press(
                mirror.revision,
                toggle,
                mirror.nodes[&toggle].generation,
                at
            ));
            assert!(
                !mirror
                    .apply(&session.take_and_acknowledge_delta().unwrap())
                    .whole
            );
        }
        let active = at != 2;
        assert_eq!(
            mirror.nodes[&rail].snap_port,
            active.then_some((1, 1, [0.; 4]))
        );
        for (id, x) in [("One", 0.), ("Two", 240.), ("Three", 480.)] {
            let card = &mirror.nodes[&mirror.by_test_id(id).unwrap()];
            let stop = u8::from(at > 0 && id == "Two");
            assert_eq!(
                card.snap_area,
                active.then_some((rail, [1, 0], stop, [x, 0., 240., 120.]))
            );
        }
    }
}

#[cfg(exact_native)]
#[test]
fn authored_scroll_positions_reach_the_host_without_a_layout_change() {
    let source = r#"component App:
  state y = 0
  action move:
    y = (y == 0 ? 160 : 0)
  view:
    column width=320 height=640:
      button "Move" press=move testId="move"
      scroll width=240 height=160 scrollTop=y testId="port":
        column width=240 height=480 flex-shrink=0
      scroll width=200 height=120 scrollLeft=12.5 scrollTop=4 testId="both":
        view width=600 height=400 flex-shrink=0
      scroll width=200 height=80 overflow-x="scroll" overflow-y="hidden" scroll-start="end" testId="chart":
        view width=600 height=80 flex-shrink=0
"#;
    let (mut session, mut mirror) = boot_scroll_listener(source);
    let port = mirror.by_test_id("port").unwrap();
    let both = mirror.by_test_id("both").unwrap();
    let chart = mirror.by_test_id("chart").unwrap();
    // The canvas clamps this to its furthest offset, as it does each request.
    assert_eq!(
        mirror.nodes[&chart].requested_scroll,
        [Some(f32::MAX), None]
    );
    let button = mirror.by_test_id("move").unwrap();
    assert_eq!(mirror.nodes[&port].requested_scroll, [None, Some(0.)]);
    assert_eq!(mirror.nodes[&both].requested_scroll, [Some(12.5), Some(4.)]);
    let generation = mirror.nodes[&port].generation;
    for (at, y) in [(1, 160.), (2, 0.)] {
        assert!(session.press(
            mirror.revision,
            button,
            mirror.nodes[&button].generation,
            at
        ));
        let frame = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert!(!frame.whole);
        assert_eq!(mirror.nodes[&port].generation, generation);
        assert_eq!(mirror.nodes[&port].requested_scroll, [None, Some(y)]);
    }
}

#[test]
fn scroll_travel_tracks_padding_inside_a_border_without_moving_the_child() {
    let source = r##"component App:
  state padded = true
  action toggle:
    padded = !padded
  view:
    column:
      scroll testId="port" width=200 height=100 box-sizing="border-box" border-style="solid" border-width=10 border-color="#123456" padding-bottom=(padded ? 16 : 0):
        column testId="body" height=80 flex-shrink=0
      button "Toggle" press=toggle testId="toggle" appearance="none"
"##;
    let (mut session, mut mirror) = boot_scroll_listener(source);
    let port = mirror.by_test_id("port").unwrap();
    let body = mirror.by_test_id("body").unwrap();
    let toggle = mirror.by_test_id("toggle").unwrap();
    let initial = mirror.nodes[&body].frame;
    for (turn, travel) in [16., 0., 16.].into_iter().enumerate() {
        if turn != 0 {
            let generation = mirror.nodes[&toggle].generation;
            assert!(session.press(mirror.revision, toggle, generation, turn as u64));
            let frame = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
            assert!(!frame.whole);
        }
        let node = &mirror.nodes[&port];
        assert_eq!(mirror.nodes[&body].frame, initial);
        assert_eq!(node.content_height - node.frame[3], travel);
    }
}

#[test]
fn scroll_listeners_use_the_engine_axis_even_with_overflow_in_both_directions() {
    let source = r#"component App:
  state reading = "unreported"
  action report(left: number, top: number):
    reading = `${left},${top}`
  view:
    column width=320 height=640:
      text reading testId="reading"
      scroll width=240 height=120 overflow-x="auto" overflow-y="hidden" scroll=report testId="rail":
        row width=720 height=600 flex-shrink=0:
          text "Across"
      scroll display="flex" flex-direction="row" width=240 height=120 overflow-x="hidden" overflow-y="auto" scroll=report testId="column":
        column width=720 height=600 flex-shrink=0:
          text "Down"
      scroll width=240 height=120 overflow-x="auto" overflow-y="hidden" testId="quiet":
        row width=720 height=120 flex-shrink=0:
          text "Quiet"
"#;
    let (mut session, mut mirror) = boot_scroll_listener(source);
    let rail = mirror.by_test_id("rail").unwrap();
    let column = mirror.by_test_id("column").unwrap();
    let quiet = mirror.by_test_id("quiet").unwrap();
    assert_eq!(mirror.nodes[&rail].content_height, 120.);
    assert_eq!(mirror.nodes[&column].content_width, 240.);
    assert!(mirror.nodes[&rail].reports_scroll_x && !mirror.nodes[&rail].inert);
    assert!(!mirror.nodes[&column].reports_scroll_x);
    assert!(!mirror.nodes[&quiet].reports_scroll_x);
    assert_eq!(session.quiet_interval(rail), None);
    assert_eq!(
        session.quiet_interval(quiet),
        Some((f32::NEG_INFINITY, f32::INFINITY))
    );
    for (node, offset, expected) in [
        (rail, 480., "480,0"),
        (rail, 0., "0,0"),
        (column, 64., "0,64"),
    ] {
        assert!(session.scroll(node, offset, 1));
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(
            mirror.nodes[&mirror.by_test_id("reading").unwrap()].text,
            expected
        );
    }
}

#[test]
fn a_measured_list_reports_vertical_travel_past_wide_rows() {
    let source = r#"component App:
  state reading = "unreported"
  action report(left: number, top: number):
    reading = `${left},${top}`
  view:
    column width=320 height=640:
      text reading testId="reading"
      list id="items" virtualized=true listStyle="none" estimated-item-height=40 width=240 height=120 scroll=report testId="list":
        for i in range(80) key=i:
          column width="100%" height=40:
            view width=720 height=40 flex-shrink=0
"#;
    let (mut session, mut mirror) = boot_scroll_listener(source);
    let list = mirror.by_test_id("list").unwrap();
    assert!(mirror.nodes[&list].content_width > mirror.nodes[&list].frame[2]);
    assert!(!mirror.nodes[&list].reports_scroll_x);
    assert_eq!(session.quiet_interval(list), None);
    assert!(session.scroll(list, 400., 1));
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(
        mirror.nodes[&mirror.by_test_id("reading").unwrap()].text,
        "0,400"
    );
    assert!(!mirror.nodes[&list].reports_scroll_x);
}

#[test]
fn a_mounted_scroll_report_follows_an_axis_change() {
    let source = r#"component App:
  state across = true
  state reading = "unreported"
  action toggle:
    across = !across
  action report(left: number, top: number):
    reading = `${left},${top}`
  view:
    column width=320 height=640:
      button "Toggle" press=toggle testId="toggle"
      text (across ? "Horizontal" : "Vertical")
      text reading testId="reading"
      scroll display="flex" flex-direction=(across ? "row" : "column") width=240 height=120 overflow-x="auto" overflow-y="auto" scroll=report testId="port":
        view width=720 height=600 flex-shrink=0
"#;
    let (mut session, mut mirror) = boot_scroll_listener(source);
    let port = mirror.by_test_id("port").unwrap();
    let generation = mirror.nodes[&port].generation;
    assert!(mirror.nodes[&port].reports_scroll_x);
    for (at, across, offset, expected) in [(1, false, 64., "0,64"), (3, true, 240., "240,0")] {
        let button = mirror.by_test_id("toggle").unwrap();
        assert!(session.press(
            mirror.revision,
            button,
            mirror.nodes[&button].generation,
            at
        ));
        let frame = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert!(!frame.whole);
        assert!(frame.masks.contains_key(&port));
        assert_eq!(mirror.nodes[&port].generation, generation);
        assert_eq!(mirror.nodes[&port].reports_scroll_x, across);
        assert!(session.scroll(port, offset, at + 1));
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert_eq!(
            mirror.nodes[&mirror.by_test_id("reading").unwrap()].text,
            expected
        );
    }
}
