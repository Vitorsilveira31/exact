//! `scroll.visibleKeys` of `exactGeometry` on the canvas: which rows of a virtualized list show.

use super::*;

/// Rows of 40 points in a port of 120, below a line of 20.
const WORDS: &str = r#"type Port = { visibleKeys: string[] }
type Seen = { scroll: Port? }
component App:
  state words = range(60).map(n => `w${n}`)
  state tall = 0
  state port = 120
  state shelf = false
  resource seen = exactGeometry("words", threshold=0.5) as shape Seen
  derive shown = match seen.scroll { case some(p) => p.visibleKeys.join(","), case none => "none" }
  action swap:
    words = words.map(w => w == "w1" ? "w100" : w)
  action drop:
    words = words.filter(w => w != "w0")
  action flip:
    words = words.map(w => w == "w0" ? "w1" : w == "w1" ? "w0" : w)
  action grow:
    tall = 80
  action shorten:
    port = 60
  action clear:
    words = []
  view:
    main width=390 height="100%":
      text shown testId="status" height=20
      button "Swap" press=swap testId="swap" height=20
      button "Drop" press=drop testId="drop" height=20
      button "Flip" press=flip testId="flip" height=20
      button "Grow" press=grow testId="grow" height=20
      button "Shorten" press=shorten testId="shorten" height=20
      button "Clear" press=clear testId="clear" height=20
      OUTER
        list id="words" testId="words" virtualized=true height=port width=200 estimated-item-height=40:
          for w in words key=w:
            row height=(w == "w0" ? 40 + tall : 40) width=200:
              text w
"#;

struct App {
    session: Session,
    scene: wire::Mirror,
    now: u64,
}

impl App {
    fn open(outer: &str) -> Self {
        Self::source(&WORDS.replace("OUTER", outer))
    }

    fn source(source: &str) -> Self {
        let plan = contract::compile(source).unwrap();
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
        let mut app = Self {
            session,
            scene,
            now: 1,
        };
        app.show();
        app
    }

    fn show(&mut self) {
        while let Some(delta) = self.session.take_and_acknowledge_delta() {
            self.scene.apply(&delta);
        }
    }

    fn id(&self, name: &str) -> u32 {
        self.scene.by_test_id(name).unwrap()
    }

    fn shown(&self) -> String {
        self.scene.texts_under(self.id("status")).concat()
    }

    fn scroll(&mut self, name: &str, offset: f64) -> String {
        self.now += 1;
        assert!(self.session.scroll(self.id(name), offset, self.now));
        self.show();
        self.shown()
    }

    fn press(&mut self, name: &str) -> String {
        let id = self.id(name);
        let generation = self.scene.nodes[&id].generation;
        self.now += 1;
        let revision = self.scene.revision;
        assert!(self.session.press(revision, id, generation, self.now));
        self.show();
        self.shown()
    }
}

#[test]
fn a_row_shows_from_half_of_its_height() {
    let mut app = App::open("column:");
    assert_eq!(app.shown(), "w0,w1,w2", "the first scene already says it");
    assert_eq!(app.scroll("words", 20.), "w0,w1,w2,w3", "20 of 40 points");
    assert_eq!(app.scroll("words", 21.), "w1,w2,w3", "19 of 40 points");
    assert_eq!(app.scroll("words", 19.), "w0,w1,w2");
    assert_eq!(app.scroll("words", 1000.), "w25,w26,w27");
}

#[test]
fn a_change_of_the_rows_changes_the_keys() {
    let mut app = App::open("column:");
    assert_eq!(app.press("swap"), "w0,w100,w2", "the first key is the same");
    assert_eq!(app.press("grow"), "w0", "the first row now fills the port");
    assert_eq!(app.press("drop"), "w100,w2,w3");
    assert_eq!(app.press("shorten"), "w100,w2", "20 of 40 points");
    assert_eq!(app.press("clear"), "", "a measured list without rows");

    let mut app = App::open("column:");
    assert_eq!(app.press("flip"), "w1,w0,w2", "in the order of the list");
}

#[test]
fn a_row_that_grows_above_the_reader_changes_nothing() {
    let mut app = App::open("column:");
    assert_eq!(app.scroll("words", 80.), "w2,w3,w4");
    assert_eq!(app.press("grow"), "w2,w3,w4", "the list keeps its place");
}

#[test]
fn a_covered_page_shows_no_rows() {
    let mut app = App::source(
        r#"type Port = { visibleKeys: string[] }
type Seen = { scroll: Port? }
routes nav
  words "/" Words
    word "/word" Word
component App:
  resource seen = exactGeometry("words") as shape Seen
  action open:
    nav = push(nav, "/word")
  action close:
    nav = back(nav)
  view:
    main width=390 height="100%":
      text (seen.scroll?.visibleKeys ?? ["none"]).join(",") testId="status" height=20
      button "Open" press=open testId="open" height=20
      button "Close" press=close testId="close" height=20
      outlet
component Words:
  view:
    list id="words" testId="words" virtualized=true height=80 width=200 estimated-item-height=40:
      for w in ["a", "b", "c", "d"] key=w:
        row height=40 width=200:
          text w
component Word:
  view:
    column:
      text "One word"
"#,
    );
    assert_eq!(app.shown(), "a,b");
    assert_eq!(app.press("open"), "");
    assert_eq!(app.press("close"), "a,b");
}

/// The canvas asks for the interval when a report gave it no scene. It must not get the one of an
/// older offset, or a finger that turns back would pass a row in silence.
#[test]
fn a_turn_back_while_a_scene_is_on_its_way_is_reported() {
    let mut app = App::open("column:");
    let list = app.id("words");
    assert!(app.session.scroll(list, 21., 10));
    let scene = app.session.take_delta().expect("w0 left").to_vec();
    assert!(app.session.scroll(list, 61., 11));
    assert!(app.session.take_delta().is_none(), "one scene at a time");
    assert_eq!(app.session.hand_quiet_interval(list), None);
    app.scene.apply(&scene);
    assert!(app.session.acknowledge_in_flight());
    app.show();
    assert_eq!(app.shown(), "w2,w3,w4");
    let (lo, hi) = app.session.quiet_interval(list).unwrap();
    assert!(
        60. < lo && lo <= 61. && 61. <= hi && hi < 100.,
        "{lo}..{hi}"
    );
}

#[test]
fn a_scroller_around_the_list_cuts_its_rows() {
    // 100 points of the outer port are left for the list, then 40.
    let mut app =
        App::open("scroll testId=\"page\" height=100 width=200:\n       column height=600:");
    assert_eq!(app.shown(), "w0,w1,w2", "20 of 40 points");
    assert_eq!(
        app.scroll("page", 61.),
        "w2",
        "the first two rows are above"
    );
    assert_eq!(app.scroll("page", 200.), "");
    assert_eq!(app.scroll("page", 0.), "w0,w1,w2");
    let page = app.id("page");
    assert_eq!(app.session.quiet_interval(page), None, "each report counts");
    assert_eq!(app.scroll("words", 40.), "w1,w2,w3");
}

#[test]
fn a_shelf_around_the_list_counts_the_width_of_a_row() {
    let mut app = App::open(
        "scroll testId=\"shelf\" height=140 width=200 overflow-x=\"auto\" overflow-y=\"hidden\":\n       row width=600:",
    );
    let shelf = app.id("shelf");
    assert!(app.scene.nodes[&shelf].reports_scroll_x);
    assert_eq!(app.scroll("shelf", 100.), "w0,w1,w2", "half of the width");
    assert_eq!(app.scroll("shelf", 101.), "");
    assert_eq!(app.scroll("shelf", 80.), "w0,w1,w2");
    // With 60% of the width, a row needs five sixths of its height.
    assert_eq!(app.scroll("words", 7.), "w1,w2");
    assert_eq!(app.scroll("words", 6.), "w0,w1,w2");
}

#[test]
fn a_quiet_list_keeps_its_answer() {
    let mut app = App::open("column:");
    let list = app.id("words");
    let mut moves = 0;
    for start in 0..200 {
        let at = f64::from(start) * 1.25;
        let before = app.scroll("words", at);
        // At an offset where a row enters or leaves, each report counts.
        let Some((lo, hi)) = app.session.quiet_interval(list) else {
            continue;
        };
        assert!((lo..=hi).contains(&(at as f32)), "{at} in {lo}..{hi}");
        for offset in [lo, hi].map(|n| f64::from(n).clamp(0., 2000.)) {
            if (offset - at).abs() < 200. {
                moves += 1;
                assert_eq!(app.scroll("words", offset), before, "{at} to {offset}");
            }
        }
        app.scroll("words", at);
    }
    assert!(moves > 200, "{moves}");
}

#[test]
fn any_part_of_a_row_shows_without_a_threshold() {
    let source = WORDS.replace(", threshold=0.5", "");
    let mut app = App::source(&source.replace("OUTER", "column:"));
    assert_eq!(
        app.shown(),
        "w0,w1,w2",
        "the next row only touches the edge"
    );
    assert_eq!(app.scroll("words", 1.), "w0,w1,w2,w3");
    assert_eq!(app.scroll("words", 40.), "w1,w2,w3");
}

#[test]
fn a_loop_keyed_by_a_number_gives_numbers() {
    let mut app = App::source(
        r#"type Port = { visibleKeys: number[] }
type Seen = { scroll: Port? }
component App:
  resource seen = exactGeometry("days", threshold=1) as shape Seen
  view:
    main width=390 height="100%":
      text `${(seen.scroll?.visibleKeys ?? []).join(",")}` testId="status"
      list id="days" testId="days" virtualized=true height=100 estimated-item-height=30:
        for day in range(40) key=day:
          row height=50 width=200:
            text `${day}`
"#,
    );
    assert_eq!(app.shown(), "0,1");
    assert_eq!(app.scroll("days", 25.), "1", "only one whole row");
    assert_eq!(app.scroll("days", 100.), "2,3");
}

/// The compiler cannot compare the keys of lists whose ids are computed.
#[test]
fn computed_ids_check_both_key_types() {
    let mut app = App::source(
        r#"type Words = { visibleKeys: string[] }
type Numbers = { visibleKeys: number[] }
type Names = { scroll: Words? }
type Counts = { scroll: Numbers? }
component App:
  state first = "counts"
  state second = "names"
  resource names = exactGeometry("names", threshold=0.5) as shape Names
  resource counts = exactGeometry("counts", threshold=0.5) as shape Counts
  action swap:
    first = first == "names" ? "counts" : "names"
    second = second == "names" ? "counts" : "names"
  view:
    main width=390 height="100%":
      text `${(names.scroll?.visibleKeys ?? []).join(",")}|${(counts.scroll?.visibleKeys ?? []).join(",")}` testId="status" height=20
      button "Swap" press=swap testId="swap" height=20
      list id=first virtualized=true height=120 estimated-item-height=40:
        for i in range(60) key=`w${i}`:
          row height=40 width=200:
            text "Row"
      list id=second virtualized=true height=120 estimated-item-height=40:
        for i in range(60) key=i:
          row height=40 width=200:
            text "Row"
"#,
    );
    assert_eq!(app.shown(), "|");
    #[cfg(exact_android_diagnostics)]
    eprintln!("before input");
    for _ in 0..2 {
        assert_eq!(app.press("swap"), "w0,w1,w2|0,1,2");
        assert_eq!(app.press("swap"), "|");
    }
}

/// A list that takes the id before its rows arrive shows no keys before or after.
#[test]
fn a_computed_id_checks_the_rows_that_arrive_later() {
    let mut app = App::source(
        r#"type Port = { visibleKeys: number[] }
type Seen = { scroll: Port? }
component App:
  state name = "counts"
  state words = range(0).map(n => `w${n}`)
  resource counts = exactGeometry("counts", threshold=0.5) as shape Seen
  derive shown = match counts.scroll { case some(p) => `${p.visibleKeys.length}`, case none => "none" }
  action fill:
    words = range(60).map(n => `w${n}`)
  view:
    main width=390 height="100%":
      text shown testId="status" height=20
      button "Fill" press=fill testId="fill" height=20
      list id=name virtualized=true height=120 estimated-item-height=40:
        for w in words key=w:
          row height=40 width=200:
            text w
"#,
    );
    assert_eq!(app.shown(), "0");
    #[cfg(exact_android_diagnostics)]
    eprintln!("before input");
    assert_eq!(app.press("fill"), "0");
}

/// The warnings that a test of this file logs before and after its first input. The host writes its
/// development log to stderr off device, so the test runs in a process of its own.
#[cfg(all(exact_android_diagnostics, not(target_os = "android")))]
fn warnings(test: &str) -> [Vec<String>; 2] {
    let output = std::process::Command::new(std::env::current_exe().unwrap())
        .args(["--exact", &format!("visible_keys::{test}"), "--nocapture"])
        .output()
        .unwrap();
    let log = String::from_utf8(output.stderr).unwrap();
    assert!(output.status.success(), "{log}");
    let (first, later) = log.split_once("before input").unwrap();
    [first, later].map(|part| {
        let lines = part
            .lines()
            .filter(|line| line.starts_with("`visibleKeys`"));
        let mut lines: Vec<_> = lines.map(String::from).collect();
        lines.sort_unstable();
        lines
    })
}

#[cfg(all(exact_android_diagnostics, not(target_os = "android")))]
#[test]
fn visible_keys_warnings_arrive_together_and_only_once() {
    let [first, later] = warnings("computed_ids_check_both_key_types");
    assert_eq!(
        first,
        [
            exact_core_plan::visible_keys_mismatch("counts", "number"),
            exact_core_plan::visible_keys_mismatch("names", "string"),
        ]
    );
    assert!(later.is_empty(), "{later:?}");
}

#[cfg(all(exact_android_diagnostics, not(target_os = "android")))]
#[test]
fn rows_that_arrive_later_are_warned_about() {
    let [first, later] = warnings("a_computed_id_checks_the_rows_that_arrive_later");
    assert!(first.is_empty(), "{first:?}");
    assert_eq!(
        later,
        [exact_core_plan::visible_keys_mismatch("counts", "number")]
    );
}

/// Drag as the canvas does: an offset inside the last interval is not reported.
#[test]
fn a_drag_that_reports_only_outside_the_interval_keeps_the_keys() {
    for (argument, least) in [("", 1.), (", threshold=0.5", 20.), (", threshold=1", 40.)] {
        let source = WORDS.replace(", threshold=0.5", argument);
        let mut app = App::source(&source.replace("OUTER", "column:"));
        let list = app.id("words");
        for at in (0..=90)
            .chain((0..90).rev())
            .map(|step| f64::from(step) * 5.)
        {
            let quiet = app.session.hand_quiet_interval(list);
            if !quiet.is_some_and(|(lo, hi)| (lo..=hi).contains(&(at as f32))) {
                app.scroll("words", at);
            }
            let shows = |row: &i32| {
                let top = f64::from(*row) * 40. - at;
                (top + 40.).min(120.) - top.max(0.) >= least
            };
            let rows: Vec<_> = (0..60).filter(shows).map(|row| format!("w{row}")).collect();
            assert_eq!(
                app.shown(),
                rows.join(","),
                "{argument} at {at} in {quiet:?}"
            );
        }
    }
}

#[test]
fn a_list_that_starts_without_rows_shows_none_of_them() {
    let source = WORDS
        .replace(
            "words = range(60).map(n => `w${n}`)",
            "words: string[] = []",
        )
        .replace("words = []", "words = [\"w0\", \"w1\"]");
    let mut app = App::source(&source.replace("OUTER", "column:"));
    assert_eq!(app.shown(), "", "laid out without rows");
    assert_eq!(app.press("clear"), "w0,w1", "the first rows");
}

/// The canvas holds an offset in 32 bits, which are 1/32 of a point apart from 262,144 on.
#[test]
fn a_far_list_reports_the_edge_of_a_row() {
    let source = WORDS.replace("range(60)", "range(20000)");
    for (argument, least) in [("", 0.03), (", threshold=0.5", 20.)] {
        let source = source.replace(", threshold=0.5", argument);
        let mut app = App::source(&source.replace("OUTER", "column:"));
        let list = app.id("words");
        for start in [262_130., 524_410., 700_010.] {
            app.scroll("words", start);
            for at in (0..=60).chain((0..60).rev()).map(|n| start + f64::from(n)) {
                let quiet = app.session.hand_quiet_interval(list);
                if !quiet.is_some_and(|(lo, hi)| (lo..=hi).contains(&(at as f32))) {
                    app.scroll("words", at);
                }
                let first = (at / 40.) as i32;
                let rows: Vec<_> = (first..first + 5)
                    .filter(|row| {
                        let top = f64::from(*row) * 40. - at;
                        (top + 40.).min(120.) - top.max(0.) >= least
                    })
                    .map(|row| format!("w{row}"))
                    .collect();
                assert_eq!(
                    app.shown(),
                    rows.join(","),
                    "{argument} at {at} in {quiet:?}"
                );
            }
        }
    }
}

#[test]
fn the_border_of_a_clipping_box_covers_rows() {
    for overflow in ["hidden", "clip"] {
        let outer =
            format!("column height=80 overflow=\"{overflow}\" border=\"20px solid black\":");
        assert_eq!(
            App::open(&outer).shown(),
            "w0,w1",
            "80 points inside the border"
        );
    }
}
