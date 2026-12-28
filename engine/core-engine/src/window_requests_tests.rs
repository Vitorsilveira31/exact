//! LLP 1172.008.001 D4, D5: what a host reads after each revision.
use super::Capture;
use crate::screen_tests::App;
use exact_engine_api::{Engine, Verdict};

const NOWHERE: Capture = Capture {
    shown: false,
    mounted: false,
};
const SHOWN: Capture = Capture {
    shown: true,
    mounted: true,
};
const MOUNTED: Capture = Capture {
    shown: false,
    mounted: true,
};

#[test]
fn the_last_displayed_element_ends_the_request() {
    let mut app = App::new(
        r#"component App
  state first = false
  state second = false
  state open = true
  state word = "none"
  action one
    first = !first
  action two
    second = !second
  action fold
    open = !open
  action garble
    word = "all"
  view
    column
      button "One" press=one testId="one"
      button "Two" press=two testId="two"
      button "Fold" press=fold testId="fold"
      button "Garble" press=garble testId="garble"
      column display=(open ? "flex" : "none")
        if first
          column screencapture="none"
        if second
          text "second" screencapture=word
"#,
    );
    assert_eq!(app.engine.capture(), NOWHERE);
    for (press, now) in [
        ("one", SHOWN),
        ("two", SHOWN),
        ("one", SHOWN),
        ("fold", MOUNTED),
        ("fold", SHOWN),
        ("garble", NOWHERE),
        ("one", SHOWN),
        ("one", NOWHERE),
    ] {
        app.press(press);
        assert_eq!(app.engine.capture(), now, "after {press}");
    }
}

#[test]
fn a_page_above_covers_the_request_and_an_open_dialog_makes_one() {
    let mut app = App::new(
        r#"routes nav
  tab home "/"
    item "/item"
  notfound
component App
  action open
    nav = push(nav, "/item")
  action close
    nav = back(nav)
  view
    main navigationKey=`${top(nav).id}`
      for t in nav.tabs key=t.name
        for e in t.stack key=e.id
          column navigationKey=`${e.id}`
            if e.name == "home"
              text "code" screencapture="none"
              button "Open" press=open testId="open"
            else
              button "Ask" command="show-modal" commandfor="ask" testId="ask"
              button "Close" press=close testId="close"
      dialog id="ask" aria-label="Ask"
        column screencapture="none"
          button "Done" command="close" commandfor="ask" testId="done"
"#,
    );
    assert_eq!(app.engine.capture(), SHOWN);
    for (press, now) in [
        ("open", MOUNTED),
        ("ask", SHOWN),
        ("done", MOUNTED),
        ("close", SHOWN),
    ] {
        app.press(press);
        assert_eq!(app.engine.capture(), now, "after {press}");
    }
}

#[test]
fn a_refused_revision_and_the_end_of_a_session_keep_the_answer_right() {
    let mut app = App::unopened(
        r#"component App
  state on = false
  action flip
    on = !on
  view
    column
      button "Flip" press=flip testId="flip"
      if on
        text "code" screencapture="none"
"#,
    );
    app.engine.open("/").unwrap();
    app.present();
    let node = app.node("flip");
    let flip = exact_engine_api::Event::Press { node };
    assert_eq!(app.post(flip), Verdict::Accepted);
    app.refuse();
    app.present();
    assert_eq!(app.engine.capture(), SHOWN);
    while !app.engine.retire_step() {}
    assert_eq!(app.engine.capture(), NOWHERE);
}

#[test]
fn the_brightest_displayed_element_sets_the_level() {
    let mut app = App::new(
        r#"component App
  state level = 0.25
  state ticket = false
  state open = true
  action brighter
    level = level + 0.5
  action flip
    ticket = !ticket
  action fold
    open = !open
  view
    column
      button "Brighter" press=brighter testId="brighter"
      button "Flip" press=flip testId="flip"
      button "Fold" press=fold testId="fold"
      column screenbrightness=level
        text "lamp"
      column display=(open ? "flex" : "none")
        if ticket
          column screenbrightness=0.5
"#,
    );
    assert_eq!(app.engine.screen_brightness(), Some(0.25));
    for (press, now) in [
        ("flip", Some(0.5)),
        ("fold", Some(0.25)),
        ("fold", Some(0.5)),
        ("brighter", Some(0.75)),
        ("brighter", Some(0.5)),
        ("flip", None),
    ] {
        app.press(press);
        assert_eq!(app.engine.screen_brightness(), now, "after {press}");
    }
    while !app.engine.retire_step() {}
    assert_eq!(app.engine.screen_brightness(), None);
}

#[test]
fn only_a_level_from_0_to_1_asks_for_a_brightness() {
    let mut app = App::new(
        r#"component App
  state level = 0
  action up
    level = level + 1
  action down
    level = level - 1
  view
    column screenbrightness=level
      button "Up" press=up testId="up"
      button "Down" press=down testId="down"
"#,
    );
    assert_eq!(app.engine.screen_brightness(), Some(0.0));
    for (press, now) in [
        ("up", Some(1.0)),
        ("up", None),
        ("down", Some(1.0)),
        ("down", Some(0.0)),
        ("down", None),
        ("up", Some(0.0)),
    ] {
        app.press(press);
        assert_eq!(app.engine.screen_brightness(), now, "after {press}");
    }
}
