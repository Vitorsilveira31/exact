//! `scrollend` on a scroller of the canvas, from the wire bit to the action.

use super::*;

const PAGER: &str = r#"component App:
  state at = 0
  state ends = 0
  action moved(x: number, y: number):
    at = x
  action ended:
    ends = ends + 1
  view:
    main width=390 height="100%":
      text `at ${at} ends ${ends}` testId="status"
      scroll width=390 height=300 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll=moved scrollend=ended testId="pager":
        row height="100%":
          for i in [0, 1, 2, 3, 4] key=i:
            column width=390 height="100%" flex="none" scroll-snap-align="start":
              text `Page ${i + 1}`
"#;

/// The canvas follows a row only along the axis it was told to.
#[test]
fn a_pager_that_hears_only_scrollend_reports_along_its_own_axis() {
    let plan = contract::compile(&PAGER.replace(" scroll=moved", "")).unwrap();
    let viewport = exact_engine_api::DEFAULT_VIEWPORT;
    let insets = SafeAreaInsets::default();
    let mut session = Session::boot(&plan.encode(), 1, viewport, insets, FixedMeasure).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let node = &scene.nodes[&scene.by_test_id("pager").unwrap()];
    assert!(node.autofocus && node.reports_scroll_x);
}

#[test]
fn a_pager_at_rest_runs_scrollend_once_with_the_last_offset() {
    let plan = contract::compile(PAGER).unwrap();
    let mut session = Session::boot(
        &plan.encode(),
        1,
        exact_engine_api::DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let status = |scene: &wire::Mirror| {
        let id = scene.by_test_id("status").unwrap();
        scene.texts_under(id).concat()
    };
    let pager = scene.by_test_id("pager").unwrap();
    let node = &scene.nodes[&pager];
    assert!(node.reports_scroll_x);
    assert!(node.autofocus, "the bit that asks a scroller for its end");
    let generation = node.generation;

    assert!(session.scroll(pager, 380., 1));
    let shown = scene.revision;
    // The report above published a revision that the canvas has not shown yet.
    assert!(session.native_event(shown, pager, generation, 255, "390.0/1560.0".into(), 2));
    while let Some(delta) = session.take_and_acknowledge_delta() {
        scene.apply(&delta);
    }
    assert_eq!(status(&scene), "at 390 ends 1");

    session.native_event(shown, pager, generation + 1, 255, "0/1560".into(), 3);
    assert!(
        session.take_delta().is_none(),
        "a replaced pager ends nothing"
    );
}

const FEED: &str = r#"component App:
  state seen = 0
  state moves = 0
  state ended = ""
  action moved(left: number, top: number):
    seen = top
    moves = moves + 1
  action rested:
    ended = `offset ${seen} after ${moves}, mark at ${round(frame("mark").y)}`
  view:
    column width=390 height="100%":
      text ended height=40 testId="status"
      scroll width=390 height=600 scroll=moved scrollend=rested testId="feed":
        box position="relative" height=3000:
          box id="mark" position="absolute" left=0 top=1500 width=100 height=20
"#;

#[test]
fn a_long_scroll_ends_at_the_offset_it_last_reported() {
    let plan = contract::compile(FEED).unwrap();
    let mut session = Session::boot(
        &plan.encode(),
        1,
        exact_engine_api::DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let feed = scene.by_test_id("feed").unwrap();
    let node = &scene.nodes[&feed];
    let (generation, top) = (node.generation, node.frame[1]);
    let mut end = |last: Option<f32>, text: String, now| {
        if let Some(offset) = last {
            assert!(session.scroll(feed, f64::from(offset), now));
        }
        let ended = session.native_event(scene.revision, feed, generation, 255, text, now + 1);
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let status = scene.by_test_id("status").unwrap();
        (ended, scene.texts_under(status).concat())
    };

    for (moves, offset) in [96.5_f32, 1181.3, 2400.].into_iter().enumerate() {
        let (ended, status) = end(
            Some(offset),
            format!("{offset:?}/2400.0"),
            10 * moves as u64,
        );
        assert!(ended);
        let mark = (top + 1500. - offset).round();
        assert_eq!(
            status,
            format!(
                "offset {} after {}, mark at {mark}",
                f64::from(offset),
                moves + 1
            )
        );
    }
    // The canvas can keep its last movement to itself, so the end is the first to bring it.
    let (_, rested) = end(None, "1200.5/2400.0".into(), 50);
    let mark = (top + 1500. - 1200.5).round();
    assert_eq!(rested, format!("offset 1200.5 after 4, mark at {mark}"));
    // Each scroll moves the feed, so an end that ran would write another offset or count.
    for (now, bad) in [
        "",
        "/",
        "1181.3",
        "1181.3/",
        "NaN/2400.0",
        "1181.3/Infinity",
        "é/2400.0",
    ]
    .into_iter()
    .enumerate()
    {
        let (_, status) = end(Some(100. * now as f32), bad.into(), 60 + 2 * now as u64);
        assert_eq!(status, rested, "{bad:?} ends nothing");
    }
}
