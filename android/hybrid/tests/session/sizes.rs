//! A `resize` listener on Android hears its content box after each shown revision.
use super::wire::Mirror;
use exact_android::{flight::FlightState, FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

const APP: &str = r#"
component App:
  state page = 0
  state pane = "pending"
  state reports = 0
  state wide = false
  state label = 0
  state story = 0
  state self = 100
  state other = 0
  state hidden = true
  state folded = 0
  state folds = 0
  action paged(width: number, height: number):
    page = width
  action sized(width: number, height: number, rect: DOMRectReadOnly):
    pane = `${width}x${height} at ${rect.left}`
    reports = reports + 1
  action labelled(width: number, height: number):
    label = width
  action told(width: number, height: number):
    story = height
  action grow(width: number, height: number):
    self = width + 10
  action unfolded(width: number, height: number):
    folded = width
    folds = folds + 1
  action fold:
    hidden = !hidden
  action widen:
    wide = !wide
  action touch:
    other = other + 1
  view:
    column width="100%" resize=paged:
      column width=(wide ? 220 : 120) height=60 box-sizing="border-box" padding=8 border-width=2 border-style="solid" border-color="black" resize=sized:
        text "Pane"
      text (wide ? "Every day of the week" : "Today") align-self="flex-start" resize=labelled
      column width=200 height=20 overflow="hidden":
        text "A story of several lines that does not fit into the box" flex-shrink=0 resize=told
      if story > 20:
        text "Read more" testId="more"
      view width=self height=4 resize=grow
      view display=(hidden ? "none" : "flex") width=70 height=4 resize=unfolded
      text `${page}|${pane}|${reports}|${label}|${self}|${other}|${folded}|${folds}` testId="state"
      button "Widen" press=widen testId="widen"
      button "Touch" press=touch testId="touch"
      button "Fold" press=fold testId="fold"
"#;

struct App {
    session: Session,
    mirror: Mirror,
}

impl App {
    fn boot(source: &str) -> Self {
        let plan = contract::compile(source).unwrap().encode();
        let viewport = Viewport {
            width: 390.,
            height: 844.,
            font: 16.,
        };
        let session = Session::boot(&plan, 1, viewport, Default::default(), FixedMeasure).unwrap();
        Self {
            session,
            mirror: Mirror::default(),
        }
    }

    /// Show revisions as the owner thread does until none is left. Returns how many were shown.
    fn settle(&mut self) -> usize {
        for shown in 0..8 {
            let Some(delta) = self.session.take_and_acknowledge_delta() else {
                return shown;
            };
            self.mirror.apply(&delta);
        }
        panic!("the sizes never settle");
    }

    fn state(&self) -> Vec<&str> {
        let id = self.mirror.by_test_id("state").unwrap();
        self.mirror.nodes[&id].text.split('|').collect()
    }

    fn press(&mut self, name: &str) {
        let id = self.mirror.by_test_id(name).unwrap();
        let generation = self.mirror.nodes[&id].generation;
        let revision = self.mirror.revision;
        assert!(self.session.press(revision, id, generation, 0));
    }
}

#[test]
fn a_listener_hears_its_content_box_at_mount_and_at_each_change() {
    let mut app = App::boot(APP);
    // The first revision shows the boxes, the second what their listeners did.
    assert_eq!(app.settle(), 2);
    let first: Vec<_> = app.state().into_iter().map(String::from).collect();
    assert_eq!(first[..3], ["390", "100x40 at 8", "1"]);
    assert!(first[3].parse::<f64>().unwrap() > 0., "{first:?}");
    assert!(app.mirror.by_test_id("more").is_some());
    // A listener that changes its own box hears that size no second time.
    assert_eq!(first[4], "110");

    app.press("touch");
    assert_eq!(app.settle(), 1);
    assert_eq!(app.state()[..5], first[..5]);
    assert_eq!(app.state()[5], "1");

    app.press("widen");
    app.settle();
    assert_eq!(app.state()[1..3], ["200x40 at 8", "2"]);
    let label: f64 = app.state()[3].parse().unwrap();
    assert!(label > first[3].parse().unwrap(), "{label}");

    let turned = Viewport {
        width: 844.,
        height: 390.,
        font: 16.,
    };
    app.session.resize(turned, SafeAreaInsets::default(), 0);
    app.settle();
    assert_eq!(app.state()[..3], ["844", "200x40 at 8", "2"]);
}

#[test]
fn a_listener_that_is_not_displayed_hears_zero() {
    let mut app = App::boot(APP);
    app.settle();
    assert_eq!(app.state()[6..], ["0", "1"]);
    for heard in [["70", "2"], ["0", "3"], ["70", "4"]] {
        app.press("fold");
        app.settle();
        assert_eq!(app.state()[6..], heard);
    }
}

#[test]
fn a_new_mount_hears_the_size_that_the_last_one_had() {
    let mut app = App::boot(
        r#"
component App:
  state shown = true
  state reports = 0
  action sized(width: number, height: number):
    reports = reports + 1
  action swap:
    shown = !shown
  view:
    column:
      if shown:
        view width=50 height=5 resize=sized
      text `${reports}` testId="state"
      button "Swap" press=swap testId="swap"
"#,
    );
    app.settle();
    for reports in ["1", "2"] {
        assert_eq!(app.state(), [reports]);
        app.press("swap");
        app.settle();
        assert_eq!(app.state(), [reports]);
        app.press("swap");
        app.settle();
    }
}

#[test]
fn a_press_before_the_revision_is_shown_loses_no_size() {
    let mut app = App::boot(APP);
    app.settle();
    app.press("widen");
    let delta = app.session.take_delta().unwrap().to_vec();
    let FlightState::InFlight {
        flight_seq,
        revision,
        generation,
        ..
    } = app.session.flight_state()
    else {
        panic!("the wider pane is on its way");
    };
    app.press("touch");
    assert!(app
        .session
        .acknowledge_delta(flight_seq, revision, generation));
    app.mirror.apply(&delta);
    app.settle();
    assert_eq!(app.state()[1..3], ["200x40 at 8", "2"]);
    assert_eq!(app.state()[5], "1");
}

#[test]
fn a_refused_revision_reports_nothing_until_it_is_shown() {
    let mut app = App::boot(APP);
    assert!(app.session.take_delta().is_some());
    let FlightState::InFlight {
        flight_seq,
        revision,
        generation,
        ..
    } = app.session.flight_state()
    else {
        panic!("the first revision is on its way");
    };
    assert!(app.session.refuse_delta(flight_seq, revision, generation));
    let whole = app.session.take_and_acknowledge_delta().unwrap();
    app.mirror.apply(&whole);
    assert_eq!(app.state()[1..3], ["pending", "0"]);
    app.settle();
    assert_eq!(app.state()[1..3], ["100x40 at 8", "1"]);
}

#[test]
fn a_text_hears_when_it_is_cut_and_when_it_shows_all_its_words() {
    let mut app = App::boot(
        r#"
component App:
  state meaning = "one two three four"
  state heard = ""
  state wide = false
  state other = 0
  action cut(truncated: bool):
    heard = `${heard}${truncated},`
  action lengthen:
    meaning = "one two three four five six seven eight nine ten eleven twelve"
  action widen:
    wide = !wide
  action touch:
    other = other + 1
  view:
    column:
      text meaning testId="meaning" width=(wide ? 380 : 90) line-clamp=2 truncationchange=cut
      text `${heard}|${other}` testId="state"
      button "Lengthen" press=lengthen testId="lengthen"
      button "Widen" press=widen testId="widen"
      button "Touch" press=touch testId="touch"
"#,
    );
    app.settle();
    let mut heard = String::from("false,");
    assert_eq!(app.state(), [heard.as_str(), "0"]);
    app.press("touch");
    app.settle();
    assert_eq!(app.state(), [heard.as_str(), "1"]);
    for (button, cut) in [
        ("lengthen", "true,"),
        ("widen", "false,"),
        ("widen", "true,"),
    ] {
        app.press(button);
        app.settle();
        heard += cut;
        assert_eq!(app.state(), [heard.as_str(), "1"], "{button}");
    }
}
