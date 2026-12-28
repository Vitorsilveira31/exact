//! Which rows stand around the reader while a page waits for the host (LLP 1172.002.001).
use super::*;

#[test]
fn a_large_pending_page_remains_covered_until_the_host_answers() {
    let mut lab = Lab::long("");
    lab.engine.set_scroll_interactive(true);
    lab.scroll(400., 7800.);
    lab.press("page");
    let row = lab.row().unwrap();
    lab.engine.set_scroll_interactive(false);
    lab.scroll(480., 10840.);
    assert_eq!(lab.row(), Some(row));
    assert!(
        lab.mounted("item-12"),
        "rest can precede placement on the host"
    );
    assert!(lab.mounted("item-88"));
    lab.notice(2, 480.);
    assert!(
        lab.mounted("item-12"),
        "the next drag can interrupt settlement"
    );
}

#[test]
fn a_pending_correction_cannot_hide_departure_in_a_quiet_interval() {
    let mut lab = Lab::from_source(&page_source("", 200, 8, 1), Some(0.));
    lab.engine.set_scroll_interactive(true);
    lab.scroll(1000., 7800.);
    lab.press("page");
    lab.scroll(1001., 8120.);
    assert_eq!(lab.row().map(|r| r.total), Some(320.));
    let quiet = lab.engine.scroll_quiet_interval(lab.list);
    assert!(
        quiet.is_none_or(|(lo, hi)| lo >= 800. && hi <= 1200.),
        "{quiet:?}"
    );
}

#[test]
fn a_live_reader_at_the_end_stays_covered_while_waiting_for_a_new_page() {
    let mut lab = Lab::from_source(&page_source("scrollFollowEnd=true", 200, 76, 76), Some(0.));
    lab.engine.set_scroll_interactive(true);
    lab.scroll(7800., 7800.);
    lab.press("add");
    assert!(
        lab.mounted("item-195"),
        "append removed the end under the finger"
    );
    assert!(lab.mounted("item-275"), "the end is not measured");
    assert!(!lab.mounted("item-240"), "mounted the intervening page");
    assert!(lab.row().is_none());
    lab.engine.set_scroll_interactive(false);
    lab.scroll(7800., 10840.);
    let row = lab.row().unwrap();
    assert_eq!(row.kind, 0);
    assert!(
        lab.mounted("item-195"),
        "rest came before the end was applied"
    );
    assert!(lab.mounted("item-275"));
    lab.answer(row, 0., 10840.);
    lab.scroll(10840., 10840.);
    assert!(!lab.mounted("item-195"));
}

#[test]
fn a_one_port_prepend_preserves_the_next_live_step() {
    let mut lab = Lab::from_source(&page_source("", 200, 5, 1), Some(0.));
    lab.engine.set_scroll_interactive(true);
    lab.scroll(1000., 7800.);
    lab.press("page");
    assert_eq!(lab.row().map(|r| r.total), Some(200.));
    assert!(lab.mounted("item-24"), "one row back would expose a spacer");
}

#[test]
fn a_collapsed_port_waits_to_publish_a_prepend_until_it_can_measure() {
    let source = source("", 200).replace(
        r#"testId="list" width="100%" height=200"#,
        r#"testId="list" width=(before > 0 && count == 200 ? 0 : 320) height=200"#,
    );
    let mut lab = Lab::from_source(&source, Some(0.));
    lab.drag_to(400., 7800.);
    lab.press("page");
    assert_eq!(lab.row(), None, "collapsed clip cannot apply a correction");
    assert!(lab.take().is_none());
    lab.press("add");
    let row = lab.row().unwrap();
    assert_eq!((row.sequence, row.total), (1, 3040.));
    assert!(lab.mounted("item-10"));
    assert!(lab.mounted("item-86"));
    lab.answer(row, 3040., 3440.);
    assert_eq!(lab.row(), None);
}

#[test]
fn a_measured_host_band_does_not_skip_measurement_of_a_short_landing() {
    let mut lab = Lab::from_source(
        r#"component App
  state changed = false
  derive rows = changed ? range(41).map(i => i - 15).concat(range(50).map(i => i + 400)).concat(range(174).map(i => i + 26)) : range(200)
  action page
    changed = true
  view
    column width="100%" height="100%"
      button testId="page" press=page
        text "Load history"
      list id="feed" virtualized=true listStyle="none" estimated-item-height=40 testId="list" width="100%" height=200
        for i in rows key=i
          row testId=`item-${i}` width="100%" height=(i >= 400 ? 4 : 40)
"#,
        Some(0.),
    );
    lab.drag_to(400., 7800.);
    lab.engine.set_scroll_interactive(true);
    lab.scroll(1000., 7800.);
    lab.press("page");
    let row = lab.row().unwrap();
    assert!(lab.mounted("item-10"), "physical clip");
    // Four of the five visible rows follow the insertion. Row 26
    // stays 40 points below the clip even while some estimates remain.
    let key = lab.find("item-26");
    let wrapper = lab.snapshot.parent(key).unwrap();
    assert_eq!(
        lab.snapshot.item(wrapper).unwrap().node.y,
        1040. + row.total
    );
    assert!(lab.mounted("item-30"), "bottom of the landing");
}

#[test]
fn a_pending_page_of_short_rows_reaches_the_bottom_of_the_live_port() {
    let mut lab = Lab::with_screen(
        r#"component App
  state before = 0
  action page
    before = 50
  view
    column width="100%" height="100%"
      button testId="page" press=page
        text "Load history"
      list id="feed" virtualized=true listStyle="none" estimated-item-height=160 testId="list" width="100%" height=600
        for i in range(before + 200) key=i - before
          row testId=`item-${i}` width="100%" height=(i < before ? 30 : 160)
            text `Row ${i}` font-size=16
"#,
        Some(0.),
        900.,
    );
    lab.engine.set_scroll_interactive(true);
    lab.scroll(600., 31400.);
    lab.press("page");
    let row = lab.row().unwrap();
    assert_eq!(row.total, 1500.);
    assert!(lab.mounted("item-20"), "top of the host port is empty");
    assert!(lab.mounted("item-39"), "bottom of the host port is empty");
    lab.scroll(720., 32900.);
    assert!(lab.mounted("item-43"), "next report did not cover the port");
}

#[test]
fn a_listener_observes_the_native_clip_while_the_landing_uses_the_new_extent() {
    let source = source("scroll=moved", 200)
        .replace(
            "  action jump",
            "  state seen = \"\"\n  action moved(x: number, y: number, e: ScrollEvent)\n    seen = `${y}:${e.firstVisibleKey ?? \"-\"}`\n  action jump",
        )
        .replace("text \"Jump\"", "text \"Jump\" testId=`seen-${seen}`");
    let mut lab = Lab::from_source(&source, Some(0.));
    lab.engine.set_scroll_interactive(true);
    lab.scroll(7400., 7800.);
    lab.run_press("page");
    lab.scroll(7480., 7800.);
    let row = lab.row().unwrap();
    assert_eq!(row.total, 3040.);
    assert!(lab.mounted("item-187"), "live clip");
    assert!(lab.mounted("item-263"), "corrected clip");
    // The host keeps the rows under the finger, so the first one is an old one.
    assert!(lab.mounted("seen-7480:187"), "native scroll listener");
    lab.engine.set_scroll_interactive(false);
    lab.scroll(7480., 10840.);
    lab.answer(row, 3040., 10520.);
    lab.scroll(10520., 10840.);
    assert!(lab.mounted("item-263"));
    assert!(!lab.mounted("item-187"));
}

#[test]
fn a_short_step_before_publication_preserves_the_anchor() {
    let mut lab = Lab::long("");
    lab.engine.set_scroll_interactive(true);
    lab.scroll(400., 7800.);
    lab.run_press("page");
    lab.scroll(480., 7800.);
    let row = lab.row().unwrap();
    assert_eq!(row.total, 3040.);
    assert!(lab.mounted("item-12"));
    assert!(lab.mounted("item-88"));
    assert!(!lab.mounted("item-50"));
    lab.engine.set_scroll_interactive(false);
    lab.scroll(480., 10840.);
    assert_eq!(lab.row(), Some(row));
    lab.answer(row, 3040., 3520.);
    lab.scroll(3520., 10840.);
    assert_eq!(lab.row(), None);
    assert!(lab.mounted("item-88"));
}

#[test]
fn a_page_prepared_while_idle_keeps_the_host_covered_before_a_drag() {
    let mut lab = Lab::long("");
    lab.drag_to(400., 7800.);
    lab.press("page");
    let row = lab.row().unwrap();
    assert_eq!(row.total, 3040.);
    assert!(
        lab.mounted("item-10"),
        "the idle edit unmounted the live port"
    );
    assert!(lab.mounted("item-86"));
    assert!(!lab.mounted("item-50"));
    lab.notice(1, 400.);
    lab.engine.set_scroll_interactive(true);
    lab.scroll(480., 10840.);
    assert_eq!(lab.row(), Some(row));
    assert!(lab.mounted("item-12"));
    assert!(lab.mounted("item-88"));
}

#[test]
fn an_idle_append_covers_both_ends_until_the_host_applies_it() {
    let mut lab = Lab::from_source(&page_source("scrollFollowEnd=true", 200, 76, 76), Some(0.));
    lab.drag_to(7800., 7800.);
    lab.press("add");
    let row = lab.row().unwrap();
    assert_eq!(row.kind, 0);
    assert!(lab.mounted("item-195"), "the old end must remain covered");
    assert!(lab.mounted("item-275"));
    assert!(!lab.mounted("item-240"));
    lab.answer(row, 0., 10840.);
    lab.scroll(10840., 10840.);
    assert!(!lab.mounted("item-195"));
    assert!(lab.mounted("item-275"));
    assert_eq!(lab.row(), None);
}

#[test]
fn a_refused_host_band_does_not_publish_an_unmeasured_displacement() {
    let mut lab = Lab::with_screen(
        r#"component App
  state before = 0
  state divisor = 0
  action page
    before = 50
  action repair
    divisor = 1
  view
    column width="100%" height="100%"
      button testId="page" press=page
        text "Load history"
      button testId="repair" press=repair
        text "Repair"
      list id="feed" virtualized=true listStyle="none" estimated-item-height=160 testId="list" width="100%" height=600
        for i in range(before + 200) key=i - before
          row testId=`item-${i}` width="100%" height=(i == 35 && i < before ? 30 / divisor : i < before ? 30 : 160)
            text `Row ${i}` font-size=16
"#,
        Some(0.),
        900.,
    );
    lab.engine.set_scroll_interactive(true);
    lab.scroll(600., 31400.);
    lab.run_press("page");
    for _ in 0..2 {
        match lab.engine.take_revision() {
            Err(message) => assert!(
                message.contains("list viewport measurement refused"),
                "{message}"
            ),
            Ok(_) => panic!("published the list without measuring its host window"),
        }
        assert_eq!(lab.row(), None);
    }
    lab.press("repair");
    let row = lab.row().unwrap();
    assert_eq!(row.total, 1500.);
    assert_eq!(row.sequence, 1);
    assert!(lab.mounted("item-39"));
    lab.answer(row, 1500., 2100.);
    lab.scroll(2100., 32900.);
    assert_eq!(lab.row(), None);
}

#[cfg(exact_host_appkit)]
#[test]
fn mac_keeps_only_the_contiguous_reserve_after_a_deferred_prepend() {
    let mut lab = Lab::from_source(
        r#"component App
  state before = 0
  state offset = 0
  action page
    before = 240
  action moved(x: number, y: number)
    offset = y
  view
    column width="100%" height="100%"
      button testId="page" press=page
        text "Load history"
      list id="feed" virtualized=true listStyle="none" estimated-item-height=5 height=96 width=120 testId="list" scroll=moved
        for i in range(before + 600) key=i - before
          view height=5 testId=`item-${i}`
"#,
        Some(0.),
    );
    lab.engine.set_scroll_interactive(true);
    lab.scroll(400., 2904.);
    lab.scroll(402., 2904.);
    lab.press("page");
    assert_eq!(lab.row().map(|r| r.total), Some(1200.));
    for at in [402., 404., 406., 410., 455.] {
        lab.scroll(at, 4104.);
        let first = (at / 5.) as i32;
        for offset in [0, 240] {
            let row = first + offset;
            assert!(lab.mounted(&format!("item-{row}")));
            assert!(lab.mounted(&format!("item-{}", row + 19)));
        }
        // The gap starts one viewport behind the destination. Its
        // presence must not make an extra two viewports look loaded.
        assert!(!lab.mounted(&format!("item-{}", first + 200)));
    }
}

#[cfg(not(any(exact_host_appkit, exact_android_canvas)))]
#[test]
fn uikit_keeps_velocity_lookahead_and_the_usual_resting_window() {
    let source = r#"component App
  view
    list virtualized=true listStyle="none" height=800 width=320 estimated-item-height=65 testId="list"
      for i in range(82) key=i
        view height=65 testId=`item-${i}`
"#;
    let mut lab = Lab::with_screen(source, Some(0.), 800.);
    lab.scroll(0., 4530.);
    lab.engine.set_scroll_interactive(true);
    lab.scroll(1600., 4530.);
    assert!(lab.mounted("item-70"));
    assert!(!lab.mounted("item-71"));
    // UIKit projects 4.5 steps ahead on a fast drag. Both samples
    // still have coverage, even though a slow coast can refill earlier.
    let hi = lab.engine.scroll_quiet_interval(lab.list).unwrap().1;
    let coast = lab.engine.scroll_coast_interval(lab.list).unwrap().1;
    assert!((2500.0..2520.0).contains(&coast));
    assert!(hi >= 2100. + 4.5 * 250., "fast limit {hi}");
    lab.engine.set_scroll_interactive(false);
    lab.scroll(1800., 4530.);
    // The visible rows end at 2,600. One more viewport ends within row 52.
    assert!(lab.mounted("item-52"));
    assert!(!lab.mounted("item-53"));
}

#[cfg(not(any(exact_host_appkit, exact_android_canvas)))]
#[test]
fn uikit_keeps_the_cached_interval_until_rows_can_change() {
    let source = r#"component App
  view
    list virtualized=true listStyle="none" height=800 width=320 estimated-item-height=200 testId="list"
      for i in range(82) key=i
        view height=200
"#;
    let mut lab = Lab::with_screen(source, Some(0.), 800.);
    lab.scroll(0., 15600.);
    lab.engine.set_scroll_interactive(true);
    lab.scroll(500., 15600.);
    let rev = lab.snapshot.header.revision;
    let hi = lab.engine.scroll_quiet_interval(lab.list).unwrap().1;
    assert_eq!(lab.engine.scroll_coast_interval(lab.list), None);
    lab.scroll(890., 15600.);
    assert_eq!(lab.snapshot.header.revision, rev);
    assert!(hi >= 990., "cached limit {hi}");
}

#[test]
fn a_prepend_inside_a_section_asks_about_rows_a_drag_passed_without_reporting() {
    let mut lab = Lab::from_source(
        r#"component App
  state extra = 0
  action add
    extra = 2
  view
    column width="100%" height="100%"
      button "Add" press=add testId="add"
      list virtualized=true listStyle="grouped" testId="list" width="100%" height=300
        for s in range(2) key=s
          section
            for i in range(80 + extra) key=i - extra
              row height=48 testId=`r-${s}-${i - extra}`
                text `Row ${i - extra}`
"#,
        Some(0.),
    );
    lab.notice(1, 0.);
    let y = |lab: &mut Lab| {
        let row = lab.find("r-0-3");
        lab.snapshot.window_frame(row).unwrap().1
    };
    let before = y(&mut lab);
    let (_, hi) = lab.engine.scroll_quiet_interval(lab.list).unwrap();
    assert!(hi > 100., "the host can withhold 100 points, {hi}");
    lab.press("add");
    assert!(y(&mut lab) > before);
    let row = lab
        .row()
        .expect("the visible rows moved within the same card");
    assert_eq!((row.kind, row.total), (2, 0.));
}
