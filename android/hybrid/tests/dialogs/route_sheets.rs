//! A modal route with declared heights opens in the window of a dialog sheet.

use super::wire::{Mirror, COVERED, DIALOG_ROOT};
use exact_android::dialogs::DialogTailRow;
use exact_android::{window::AndroidApp, FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

const APP: &str = r##"
routes nav:
  home "/":
    filters "/filters" modal detents="large,50%":
      range "/filters/range"
      help "/filters/help" modal
    draft "/draft" modal detents="medium"
    note "/note" modal detents="fit-content":
      size "/note/size"

component App:
  state asked = 0
  action open(path: string):
    nav = push(nav, path)
  action ask:
    asked = asked + 1
  view:
    main navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` testId=`page-${e.name}` position="absolute" top=0 left=0 right=0 bottom=(e.name == "note" ? "auto" : "0px"):
          text `${e.name} ${asked}`
          button "Filters" press=open("/filters") testId=`${e.name}-filters`
          button "Range" press=open("/filters/range") testId=`${e.name}-range`
          button "Help" press=open("/filters/help") testId=`${e.name}-help`
          button "Draft" press=open("/draft") testId=`${e.name}-draft`
          button "Note" press=open("/note") testId=`${e.name}-note`
          button "Size" press=open("/note/size") testId=`${e.name}-size`
          if e.name == "draft":
            button "Keep" id="back" press=ask testId="keep"
"##;

const TABS: &str = r##"
routes nav:
  tab home "/":
    list "/list":
      filters "/list/filters" modal detents="medium":
        range "/list/filters/range"
  tab settings "/settings"

component App:
  action open(path: string):
    nav = push(nav, path)
  view:
    main navigationBack="back" width="100%" height="100%":
      for t in nav.tabs key=t.name:
        column position="absolute" inset=0:
          for e in t.stack key=e.id:
            column navigationKey=`${e.id}` testId=`page-${e.name}` position="absolute" inset=0:
              button "List" press=open("/list") testId=`${e.name}-list`
              button "Filters" press=open("/list/filters") testId=`${e.name}-filters`
              button "Range" press=open("/list/filters/range") testId=`${e.name}-range`
"##;

const COVER: &str = r##"
routes nav:
  home "/":
    filters "/filters" modal detents="large,50%":
      range "/filters/range"
    note "/note" modal detents="fit-content"
    plain "/plain" modal
  notfound

component App:
  state stop = "50%"
  state serial = 0
  state writes = 0
  action open(path: string):
    nav = push(nav, path)
  action stand(at: string):
    stop = at
  action again:
    serial = serial + 1
  action turn:
    writes = writes + 1
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" viewport-fit="cover" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}` testId="page-home" position="absolute" inset=0 padding-top="var(--exact-safe-area-inset-top)":
            column height=40 testId="home-top"
            button "Filters" press=open("/filters") testId="home-filters"
            button "Note" press=open("/note") testId="home-note"
            button "Plain" press=open("/plain") testId="home-plain"
        if e.name == "filters":
          column navigationKey=`${e.id}` navigationSelectedDetent=stop navigationDetentRequest=serial navigationGrabber=(writes == 0 ? "visible" : (writes == 1 ? "hidden" : "auto")) testId="page-filters" position="absolute" inset=0 padding-top="var(--exact-safe-area-inset-top)":
            column height=40 testId="filters-top"
            button "Range" press=open("/filters/range") testId="filters-range"
            button "First" press=stand("") testId="first"
            button "None" press=stand("medium") testId="none"
            button "Again" press=again testId="again"
        if e.name == "range":
          column navigationKey=`${e.id}` testId="page-range" position="absolute" inset=0 padding-top="var(--exact-safe-area-inset-top)":
            column height=40 testId="range-top"
            button "Turn" press=turn testId="turn"
            button "Half" press=stand("50%") testId="back-half"
        if e.name == "note":
          column navigationKey=`${e.id}` testId="page-note" position="absolute" top=0 left=0 right=0 padding-top="var(--exact-safe-area-inset-top)":
            column height=40 testId="note-top"
        if e.name == "plain":
          column navigationKey=`${e.id}` testId="page-plain" position="absolute" inset=0 padding-top="var(--exact-safe-area-inset-top)":
            column height=40 testId="plain-top"
        if e.name == "notfound":
          column navigationKey=`${e.id}`:
            text "No page"
"##;

struct App(Session, Mirror);

impl App {
    fn boot() -> Self {
        Self::open(APP, "/", false)
    }

    /// Open a window at `url`. In a `rooted` one it is the only page.
    fn open(source: &str, url: &str, rooted: bool) -> Self {
        Self::open_between(source, url, rooted, SafeAreaInsets::default())
    }

    fn open_between(source: &str, url: &str, rooted: bool, bars: SafeAreaInsets) -> Self {
        let plan = contract::compile(source).unwrap().encode();
        let session = Session::new_in_app(
            &AndroidApp::from_bytes(&plan).unwrap(),
            1,
            !rooted,
            rooted,
            url,
            None,
            Viewport {
                width: 390.0,
                height: 844.0,
                font: 16.0,
            },
            bars,
            FixedMeasure,
            || {},
        );
        let mut app = App(session.unwrap(), Mirror::default());
        app.pump();
        app
    }

    fn pump(&mut self) {
        while let Some(delta) = self.0.take_and_acknowledge_delta() {
            self.1.apply(&delta);
        }
    }

    fn press(&mut self, id: &str) {
        let node = self.node(id);
        let generation = self.1.nodes[&node].generation;
        assert!(self.0.press(self.1.revision, node, generation, 1), "{id}");
        self.pump();
    }

    /// The pages in windows of their own, lowest first, with the first page of the group and its heights.
    fn sheets(&self) -> Vec<(u32, u32, &str)> {
        let Some(tail) = &self.1.dialogs else {
            return Vec::new();
        };
        let row = |id: &u32| tail.dialogs.iter().find(|r| r.node == *id).unwrap();
        let rows = tail.open_stack.iter().map(row);
        rows.map(|r| (r.node, r.root, &*r.detents)).collect()
    }

    fn top(&self) -> &DialogTailRow {
        let tail = self.1.dialogs.as_ref().unwrap();
        let top = tail.open_stack.last().unwrap();
        tail.dialogs.iter().find(|r| r.node == *top).unwrap()
    }

    fn node(&self, id: &str) -> u32 {
        let [node] = self.1.any_by_test_id(id)[..] else {
            panic!("{id}");
        };
        node
    }

    fn page(&self, name: &str) -> u32 {
        self.node(&format!("page-{name}"))
    }

    /// Whether the main window paints the page, and whether another window does.
    fn placed(&self, name: &str) -> (bool, bool) {
        let flags = self.1.nodes[&self.page(name)].flags;
        let shown = flags & COVERED == 0;
        let own = flags & DIALOG_ROOT != 0;
        (shown && !own, shown && own)
    }

    fn leave(&mut self, whole: bool) -> bool {
        let &(page, _, _) = self.sheets().last().unwrap();
        let generation = self.1.nodes[&page].generation;
        let left = self.0.dismiss_dialog(page, generation, whole, 2);
        self.pump();
        left
    }
}

#[test]
fn a_routed_sheet_keeps_its_presenter_and_its_window() {
    let mut app = App::boot();
    assert_eq!((app.sheets(), app.placed("home")), (vec![], (true, false)));

    app.press("home-filters");
    let filters = app.page("filters");
    assert_eq!(app.sheets(), [(filters, filters, "large 50%")]);
    assert_eq!(
        app.placed("home"),
        (true, false),
        "the page behind the sheet"
    );
    assert_eq!(app.placed("filters"), (false, true));

    // The sheet reports its size and the group follows it. The page behind keeps its own.
    let generation = app.1.nodes[&filters].generation;
    assert!(app.0.resize_sheet(filters, generation, 390.0, 400.0));
    app.pump();
    assert_eq!(app.1.nodes[&filters].frame[3], 400.0);
    assert_eq!(app.1.nodes[&app.page("home")].frame[3], 844.0);

    // A push changes the page and not the window.
    app.press("filters-range");
    let range = app.page("range");
    assert_eq!(app.sheets(), [(range, filters, "large 50%")]);
    assert_eq!(app.placed("filters"), (false, false));
    assert_eq!(app.placed("range"), (false, true));
    assert_eq!(app.placed("home"), (true, false));
    assert_eq!(app.1.nodes[&range].frame[3], 400.0);
    assert!(
        !app.0.resize_sheet(filters, generation, 390.0, 300.0),
        "a page that is not shown"
    );

    // Back leaves one page. A swipe leaves the group.
    assert!(app.leave(false));
    assert_eq!(app.sheets(), [(filters, filters, "large 50%")]);
    app.press("filters-range");
    assert!(app.leave(true));
    assert_eq!((app.sheets(), app.placed("home")), (vec![], (true, false)));
    assert!(app.1.any_by_test_id("page-filters").is_empty());
}

fn covered() -> App {
    open_covered(COVER)
}

fn open_covered(source: &str) -> App {
    let bars = SafeAreaInsets {
        top: 24.0,
        bottom: 48.0,
        ..SafeAreaInsets::default()
    };
    App::open_between(source, "/", false, bars)
}

/// The window of a sheet stands between the bars, so a page in it has no inset to add.
#[cfg(exact_android_canvas)]
#[test]
fn a_page_in_a_sheet_reads_the_insets_of_the_sheet() {
    let mut app = covered();
    let top = |app: &App, name: &str| app.1.nodes[&app.node(&format!("{name}-top"))].frame[1];
    assert_eq!(top(&app, "home"), 24.0, "the page in the window");

    // The sheet reports its size when it is laid out.
    app.press("home-filters");
    let filters = app.page("filters");
    let generation = app.1.nodes[&filters].generation;
    assert!(app.0.resize_sheet(filters, generation, 390.0, 400.0));
    app.pump();
    assert_eq!(top(&app, "filters"), 0.0);
    assert_eq!(top(&app, "home"), 24.0, "the page behind the sheet");

    app.press("filters-range");
    assert_eq!(top(&app, "range"), 0.0, "in the first frame of the push");
    assert!(app.leave(true));

    app.press("home-note");
    let note = app.page("note");
    let generation = app.1.nodes[&note].generation;
    assert!(app.0.resize_sheet(note, generation, 390.0, 700.0));
    app.pump();
    assert_eq!(top(&app, "note"), 0.0);
    assert_eq!(app.1.nodes[&app.page("note")].frame[3], 40.0, "fitted");
    assert!(app.leave(true));
    assert_eq!(top(&app, "home"), 24.0);

    app.press("home-plain");
    assert_eq!(app.sheets(), []);
    assert_eq!(
        top(&app, "plain"),
        24.0,
        "a modal without heights fills the window"
    );
}

#[test]
fn a_sheet_takes_the_grabber_of_its_first_page() {
    let mut app = covered();
    app.press("home-filters");
    assert_eq!(app.top().grabber, 1);
    app.press("filters-range");
    assert_eq!(app.top().grabber, 1, "a push keeps it");
    app.press("turn");
    assert_eq!(app.top().grabber, 2);
    app.press("turn");
    assert_eq!(app.top().grabber, 0);
}

/// Stops count from one in the order of the route's line. The number asks for the same one again.
#[test]
fn a_page_asks_its_sheet_for_a_height() {
    let mut app = covered();
    app.press("home-filters");
    assert_eq!(app.top().asked, [2, 0]);
    for (button, asked) in [("again", [2, 1]), ("first", [1, 1]), ("none", [0, 0])] {
        app.press(button);
        assert_eq!(app.top().asked, asked, "{button}");
    }
    app.press("filters-range");
    app.press("back-half");
    assert_eq!(
        app.top().asked,
        [2, 1],
        "a pushed page writes the same state"
    );
}

/// A bit for each stop in the order of the route's line. Zero is all of them.
#[test]
fn a_page_limits_the_stops_of_its_open_sheet() {
    let limited = COVER.replace(
        "navigationSelectedDetent=stop",
        r#"navigationSelectedDetent=stop navigationDetent=(writes == 0 ? "50% large" : (writes == 1 ? "50%" : "large"))"#,
    );
    let mut app = open_covered(&limited);
    app.press("home-filters");
    let opened = (app.top().root, app.top().generation);
    app.press("filters-range");
    for offered in [0, 0b10, 0b01] {
        assert_eq!(app.top().offered, offered);
        assert_eq!(app.top().detents, "large 50%");
        assert_eq!(app.top().asked, [2, 0], "the request keeps its place");
        app.press("turn");
    }
    assert!(app.leave(false));
    assert_eq!((app.top().root, app.top().generation), opened);

    let links = |source: &str| {
        exact_core_plan::native_tables::limits_sheet_stops(&contract::compile(source).unwrap())
    };
    assert_eq!((links(&limited), links(COVER)), (true, false));
    let mut plain = covered();
    plain.press("home-filters");
    assert_eq!(plain.top().offered, 0);
}

#[test]
fn a_page_that_handles_back_is_asked_before_its_sheet_closes() {
    let mut app = App::boot();
    app.press("home-draft");
    for whole in [true, false] {
        app.leave(whole);
        assert_eq!(app.sheets().len(), 1, "whole={whole}");
    }
    assert!(app.1.nodes.values().any(|n| n.text == "draft 2"));
}

#[test]
fn a_modal_without_heights_covers_the_window_and_the_sheet_below() {
    let mut app = App::boot();
    app.press("home-filters");
    app.press("filters-help");
    assert_eq!(app.sheets(), []);
    assert_eq!(app.placed("help"), (true, false));
    assert_eq!(app.placed("home"), (false, false));
    assert!(app.0.back(3));
    app.pump();
    assert_eq!(app.sheets().len(), 1);
    assert_eq!(app.placed("home"), (true, false));
}

/// Without heights the page is drawn in the outlet, so the page below leaves the flow.
#[cfg(exact_android_canvas)]
#[test]
fn a_modal_without_heights_opens_where_the_page_below_began() {
    let below = "bottom=(e.name == \"note\" ? \"auto\" : \"0px\")";
    let source = APP
        .replace(" detents=\"medium\"", "")
        .replace("position=\"absolute\" top=0 left=0 right=0 ", "")
        .replace(below, "height=700");
    let mut app = App::open(&source, "/", false);
    let home = app.1.nodes[&app.page("home")].frame;
    app.press("home-draft");
    assert_eq!(app.placed("draft"), (true, false));
    assert_eq!(app.1.nodes[&app.page("draft")].frame, home);
}

#[test]
fn a_page_over_a_fitted_one_takes_the_height_of_the_sheet() {
    let mut app = App::boot();
    app.press("home-note");
    let note = app.page("note");
    let fitted = app.1.nodes[&note].frame[3];
    assert!(fitted < 844.0, "{fitted}");
    app.press("note-size");
    let size = app.page("size");
    assert_eq!(app.sheets(), [(size, note, "fit-content")]);
    let generation = app.1.nodes[&size].generation;
    assert!(app.0.resize_sheet(size, generation, 390.0, fitted));
    app.pump();
    for page in [note, size] {
        assert_eq!(app.1.nodes[&page].frame[3], fitted);
    }
}

#[test]
fn only_declared_heights_link_the_sheets() {
    let linked =
        |source: &str| exact_core_link::plan_uses_route_sheets(&contract::compile(source).unwrap());
    assert!(linked(APP));
    let plain = ["large,50%", "medium", "fit-content"].map(|stops| format!(" detents=\"{stops}\""));
    let plain = plain
        .iter()
        .fold(APP.to_owned(), |app, stops| app.replace(stops, ""));
    assert!(plain.contains("modal\n") && !linked(&plain));
}

#[test]
fn a_modal_that_opens_a_window_fills_it() {
    let app = App::open(APP, "/draft", true);
    assert_eq!(app.sheets(), []);
    assert_eq!(app.placed("draft"), (true, false));
}

#[test]
fn a_sheet_over_a_tab_follows_its_own_pages() {
    let mut app = App::open(TABS, "/", false);
    app.press("home-list");
    app.press("list-filters");
    let filters = app.page("filters");
    assert_eq!(app.sheets(), [(filters, filters, "medium")]);
    assert_eq!(app.placed("list"), (true, false));
    app.press("filters-range");
    assert_eq!(app.sheets(), [(app.page("range"), filters, "medium")]);
    assert_eq!(app.placed("list"), (true, false));
    assert!(app.leave(true));
    assert_eq!((app.sheets(), app.placed("list")), (vec![], (true, false)));
}

#[cfg(exact_video)]
#[test]
fn a_sheet_with_a_video_fills_the_window() {
    let shown = r#"          if e.name == "draft":
            video src="clip.mp4" width=160 height=90
"#;
    let (above, below) = APP
        .split_once("          if e.name == \"draft\":\n")
        .unwrap();
    let source = [above, shown, below].concat();
    let mut app = App::open(&source, "/", false);
    app.press("home-draft");
    assert_eq!(app.sheets(), []);
    assert_eq!(app.placed("draft"), (true, false));
}

/// A pushed video takes the group out of its sheet, and with it the size of the sheet.
#[cfg(all(exact_video, exact_android_canvas))]
#[test]
fn a_video_in_a_sheet_moves_its_group_to_the_window() {
    let top = r#"            column height=40 testId="range-top"
"#;
    let source = COVER.replace(top, &format!("{top}            video src=\"clip.mp4\"\n"));
    let mut app = open_covered(&source);
    app.press("home-filters");
    let filters = app.page("filters");
    let generation = app.1.nodes[&filters].generation;
    assert!(app.0.resize_sheet(filters, generation, 390.0, 400.0));
    app.pump();
    app.press("filters-range");
    assert_eq!(app.sheets(), []);
    assert_eq!(app.1.nodes[&app.page("range")].frame[3], 844.0);
    assert_eq!(app.1.nodes[&app.node("range-top")].frame[1], 24.0);
}

#[test]
fn a_modal_dialog_keeps_input_when_its_page_locks() {
    let source = r#"component App:
  state locked = false
  action lock:
    locked = true
  view:
    column:
      button "Open" commandfor="draft" command="show-modal" testId="open"
      column inert=locked testId="page":
        dialog id="draft" testId="draft":
          button "Attach" press=lock testId="attach"
          button "Close" commandfor="draft" command="close" testId="close"
"#;
    let panel = source.replace("dialog id", r#"dialog popover="manual" id"#);
    let menu = panel.replace("show-modal", "show-popover");
    let pages = if cfg!(exact_android_canvas) {
        &[source, &panel, &menu][..]
    } else {
        &[source][..]
    };
    for &page in pages {
        let mut app = App::open(page, "/", false);
        app.press("open");
        app.press("attach");
        assert!(app.1.nodes[&app.node("page")].inert);
        let popover = page.contains("show-popover");
        assert_eq!(app.1.nodes[&app.node("close")].inert, popover);
        if !popover {
            assert_eq!(
                app.1.dialogs.as_ref().unwrap().open_stack,
                [app.node("draft")]
            );
            app.press("close");
            app.press("open");
            assert!(!app.1.nodes[&app.node("close")].inert);
            if page == panel {
                let mut scene = app.0.snapshot().clone();
                let dialog = app.node("draft");
                assert!(!scene.dialog_can_open(dialog, false));
                let tables = scene.tables();
                let mut header = scene.header;
                header.revision += 1;
                header.base = 0;
                header.whole = 1;
                header.tables = 0;
                let whole = exact_scene::encode_iter(
                    header,
                    &tables.roots,
                    tables.items.iter(),
                    &tables.sides,
                    vec![],
                )
                .unwrap();
                scene.apply(&whole).unwrap();
                assert!(!scene.inert(dialog));
            }
            app.press("close");
        }
        assert!(app.1.dialogs.as_ref().unwrap().open_stack.is_empty());
    }
}

#[cfg(all(exact_android_canvas, exact_android_toggles))]
#[test]
fn a_toggle_in_a_modal_panel_works_over_a_locked_page_each_time_it_opens() {
    let source = r#"component App:
  state on = false
  action set(next: bool):
    on = next
  view:
    column:
      button "Open" commandfor="panel" command="show-modal" testId="open"
      column inert=true:
        dialog id="panel" popover="manual" testId="page-panel":
          input type="checkbox" switch checked=on change=set aria-label="Sync" testId="sync"
          button "Close" commandfor="panel" command="close" testId="close"
"#;
    let mut app = App::open(source, "/", false);
    let sync = app.node("sync");
    for on in [true, false] {
        assert!(app.1.nodes[&sync].inert);
        app.press("open");
        assert_eq!(app.placed("panel"), (false, true));
        assert!(!app.1.nodes[&sync].inert);
        app.press("sync");
        let flags = app.1.nodes[&sync].flags;
        assert_eq!(flags & exact_android::FLAG_AX_CHECKED != 0, on);
        app.press("close");
    }
}

#[test]
fn the_sheet_root_owns_the_grabber_across_pushes_and_updates() {
    // Let the Keep button change only the grabber, with no text update.
    let source = APP
        .replace(" ${asked}", "")
        .replace(
            "column navigationKey=",
            r#"column navigationGrabber=(e.name == "filters" ? "hidden" : asked == 0 ? "visible" : "auto") navigationKey="#,
        );
    let mut app = App::open(&source, "/", false);
    let grabber = |app: &App| {
        let [sheet] = app.1.dialogs.as_ref().unwrap().dialogs.as_slice() else {
            panic!("expected one sheet");
        };
        sheet.grabber
    };
    app.press("home-filters");
    assert_eq!(grabber(&app), 2);
    app.press("filters-range");
    assert_eq!(
        grabber(&app),
        2,
        "a push keeps the presenting route's choice"
    );
    assert!(app.leave(true));
    app.press("home-draft");
    assert_eq!(grabber(&app), 1, "one height with an explicit handle");
    app.press("keep");
    assert_eq!(grabber(&app), 0, "return to automatic on the mounted sheet");
}

#[test]
fn the_first_page_lets_the_sheet_reach_the_top_of_the_screen() {
    let source = COVER.replace(
        "navigationGrabber=(",
        r#"navigationFullSizeContent=(writes == 0 ? "true" : "false") navigationGrabber=("#,
    );
    let mut app = App::open(&source, "/", false);
    app.press("home-filters");
    assert_eq!((app.top().full_size, app.top().grabber), (true, 1));
    app.press("filters-range");
    assert!(app.top().full_size, "a push keeps the first page's choice");
    app.press("turn");
    assert_eq!(
        (app.top().full_size, app.top().grabber),
        (false, 2),
        "a write to the open sheet"
    );

    let mut plain = App::open(COVER, "/", false);
    plain.press("home-filters");
    assert!(!plain.top().full_size);
}
