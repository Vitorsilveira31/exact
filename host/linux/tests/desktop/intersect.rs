//! `intersect` from the worker, at the offsets a scroller reports.
use super::*;
use exact_engine_api::ScrollPosition;

const ROWS: &str = r#"component App:
  state log = ""
  state shown = true
  state tick = 0
  action seen(name: string, e: IntersectionObserverEntry):
    log = `${log} ${name}${e.isIntersecting ? "+" : "-"}${e.intersectionRatio}`
  action beat:
    tick = tick + 1
  action drop:
    shown = false
  view:
    column width=200 height=200:
      text log testId="log"
      button "Beat" press=beat
      button "Drop" press=drop
      text `Tick ${tick}`
      LIST
"#;

const LIST: &str = r#"list id="rows" virtualized=true estimated-item-height=20 height=60 flex-shrink=0:
        for n in range(200) key=n:
          row height=20 flex-shrink=0:
            if n == 3 && shown:
              column width=40 height=20 MARGIN intersect=seen("r"):
                text "Row""#;

fn open(plan: exact_plan::Plan) -> Host {
    let links = api::window_links(&plan);
    Host::boot_product(plan, "/", (), (), (200, 200), links).unwrap()
}

struct Watched {
    host: Host,
    watch: crate::desktop::worker::intersect::Watch,
}

impl Watched {
    fn new(list: &str, margin: &str) -> Self {
        let source = ROWS.replace("LIST", list).replace("MARGIN", margin);
        let plan = contract::compile(&source).unwrap();
        let root = tempfile::tempdir().unwrap();
        api::describe(root.path(), &plan, false).unwrap();
        let mut watched = Self {
            host: open(plan),
            watch: Default::default(),
        };
        watched.draw();
        watched
    }

    /// Present a frame and deliver what crossed, as the worker does.
    fn draw(&mut self) {
        loop {
            self.host.frame().unwrap();
            self.watch.report(&mut self.host, 0, [0.; 2]).unwrap();
            if !self.host.stale() {
                break;
            }
        }
    }

    fn scroll(&mut self, offset: f64) {
        let list = self.host.find("rows").unwrap();
        let maximum = 200. * 20. - 60.;
        let position = ScrollPosition { offset, maximum };
        self.host.report_scroll(list, position).unwrap();
        self.draw();
    }

    fn press(&mut self, name: &str) {
        let node = named_control(&self.host, name);
        self.host.press(node).unwrap();
        self.draw();
    }

    fn log(&self) -> String {
        self.host.text("log").unwrap()
    }
}

fn named_control(host: &Host, name: &str) -> u32 {
    let shown = host.presented().unwrap();
    let mut controls = shown.controls.iter().map(|c| c.node);
    controls
        .find(|&node| host.snapshot().content_name(node).as_deref() == Some(name))
        .unwrap()
}

/// Row 3 takes the pixels from 60 to 80 of the list, below a port of 60 pixels.
#[test]
fn a_row_reports_each_crossing_once_and_nothing_after_its_removal() {
    let mut list = Watched::new(LIST, "");
    // An edge that only touches the port is inside.
    assert_eq!(list.log(), " r+0");
    list.scroll(5.);
    list.press("Beat");
    list.scroll(15.);
    assert_eq!(list.log(), " r+0");
    list.scroll(81.);
    assert_eq!(list.log(), " r+0 r-0");
    list.scroll(82.);
    list.press("Beat");
    assert_eq!(list.log(), " r+0 r-0");
    list.scroll(75.);
    assert_eq!(list.log(), " r+0 r-0 r+0.25");
    list.press("Drop");
    list.scroll(200.);
    list.scroll(70.);
    assert_eq!(list.log(), " r+0 r-0 r+0.25");
}

#[test]
fn a_margin_moves_the_edges_of_the_port() {
    // Percentages of all four sides count from the width of the port.
    for (margin, first) in [
        ("0px 0px -20px 0px", " r-0"),
        ("0px 0px 10px 0px", " r+0.5"),
        ("0px 0px 5% 0px", " r+0.5"),
        ("0px -50%", " r-0"),
    ] {
        let margin = format!("intersect-margin=\"{margin}\"");
        assert_eq!(Watched::new(LIST, &margin).log(), first, "{margin}");
    }
}

/// The row starts 40 pixels below the shortened port, so it touches the port at 40.
#[test]
fn seeded_one_pixel_scrolls_reach_a_row_that_stays_mounted() {
    let mut list = Watched::new(LIST, r#"intersect-margin="0px 0px -40px 0px""#);
    list.scroll(39.);
    let rows = list.host.find("rows").unwrap();
    let mounted = |list: &Watched| list.host.snapshot().item(rows).unwrap().children.clone();
    let before = mounted(&list);
    assert_eq!(list.log(), " r-0");
    list.scroll(40.);
    assert_eq!(list.log(), " r-0 r+0");
    list.scroll(39.);
    assert_eq!(list.log(), " r-0 r+0 r-0");
    assert_eq!(mounted(&list), before);
}

#[test]
fn a_box_reports_in_a_plain_scroller_a_clip_and_the_window() {
    let row = |name: &str, width: u32| {
        format!("column width={width} height=40 flex-shrink=0 intersect=seen(\"{name}\"):\n            text \"{name}\"")
    };
    let across = format!(
        "scroll id=\"rows\" overflow-x=\"auto\" overflow-y=\"hidden\" width=100 height=40 flex-shrink=0:\n        row width=160 height=40 flex-shrink=0:\n          {}\n          {}",
        row("a", 40),
        row("b", 120)
    );
    let mut strip = Watched::new(&across, "");
    assert_eq!(strip.log(), " a+1 b+0.5");
    strip.scroll(40.);
    assert_eq!(strip.log(), " a+1 b+0.5");
    strip.scroll(41.);
    strip.scroll(40.);
    assert_eq!(strip.log(), " a+1 b+0.5 a-0 a+0");
    // A box that hides its overflow is a viewport too, and does not scroll.
    let hidden = "column height=20 overflow=\"hidden\" flex-shrink=0:\n        column height=30 flex-shrink=0 intersect=seen(\"h\"):\n          text \"h\"";
    assert_eq!(Watched::new(hidden, "").log(), format!(" h+{}", 20. / 30.));
    let window = "column height=30 margin-top=400 intersect=seen(\"w\"):\n        text \"w\"";
    assert_eq!(Watched::new(window, "").log(), " w-0");
}

/// The same steps from the native scroll port, which a list with such a row reports one by one.
#[gtk4::test]
#[ignore = "requires a GTK display"]
fn seeded_native_scroller_reports_every_pixel_to_a_list_with_such_a_row() {
    let mut list = Watched::new(LIST, r#"intersect-margin="0px 0px -40px 0px""#);
    list.scroll(39.);
    let node = list.host.find("rows").unwrap();
    let (_, controls, _) = project::<false>(
        &mut Vec::new(),
        &list.host.surface(),
        None,
        &Visits::default(),
        false,
        &HashMap::new(),
        Pictures {
            observed: true,
            ..Default::default()
        },
        #[cfg(feature = "world-trial")]
        &mut Receipt::default(),
    )
    .unwrap();
    let control = controls
        .into_iter()
        .find(|c| c.target.node == node)
        .unwrap();
    let (sender, sent) = mpsc::channel();
    let scroll = scroll::Scroll::new(control.target, sender);
    scroll.apply(control.port.as_ref().unwrap());
    scroll.window.allocate(200, 60, -1, None);
    let before = list.log();
    for offset in [19., 20., 21., 40., 39.] {
        scroll.window.vadjustment().set_value(offset);
        let Ok(Action::Scroll(_, position)) = sent.try_recv() else {
            panic!("no report at {offset}")
        };
        list.scroll(position.offset);
        let at = list.host.engine().probe_window_position(node).unwrap();
        assert_eq!(at.offset, offset);
    }
    assert_eq!(list.log(), format!("{before} r+0 r-0"));
}

/// The worker tells an element once a frame shows it, and again only after it crosses an edge.
#[test]
fn seeded_worker_reports_a_crossing_after_the_frame_that_shows_it() {
    let source = ROWS.replace("LIST", LIST).replace("MARGIN", "");
    let host = open(contract::compile(&source).unwrap());
    let list = host.find("rows").unwrap();
    let target = Target {
        visit: 1,
        node: list,
        generation: host.snapshot().item(list).unwrap().node.generation,
    };
    let to = |offset| {
        Action::Scroll(
            target,
            ScrollPosition {
                offset,
                maximum: 3940.,
            },
        )
    };
    let frames = replies(
        host,
        [
            Action::Presented(1),
            Action::Presented(2),
            to(19.),
            to(20.),
            // The list mounts more rows below here.
            to(21.),
            Action::Presented(3),
            to(81.),
            Action::Presented(4),
            Action::Presented(5),
            Action::End,
        ],
    );
    let log = |frame: &Frame| {
        let shown = |c: &&Control| c.meta.test_id.as_deref() == Some("log");
        frame.controls.iter().find(shown).map(|c| c.title.clone())
    };
    let mut logs: Vec<_> = frames.iter().map(|f| log(f).unwrap_or_default()).collect();
    logs.dedup();
    assert_eq!(logs, ["", "r+0", "r+0 r-0"]);
    let quiet = |frame: &Frame| {
        let list = frame.controls.iter().find(|c| c.target.node == list);
        list.unwrap().port.as_ref().unwrap().quiet
    };
    assert_eq!(quiet(&frames[0]), None);
    assert!(frames[0].observed);
}

/// A sticky heading stays at the top of the port until its section leaves.
#[test]
fn seeded_a_pinned_heading_stays_in_view_with_what_it_holds() {
    let list = r#"scroll id="rows" height=60 flex-shrink=0:
        column height=100 flex-shrink=0:
          column position="sticky" top=0 height=20 flex-shrink=0 intersect=seen("h"):
            view width=20 height=20 intersect=seen("in")
        view height=400 flex-shrink=0"#;
    let mut page = Watched::new(list, "");
    assert_eq!(page.log(), " h+1 in+1");
    for offset in [21., 80., 99.] {
        page.scroll(offset);
        assert_eq!(page.log(), " h+1 in+1", "{offset}");
    }
    page.scroll(101.);
    assert_eq!(page.log(), " h+1 in+1 h-0 in-0");
}

/// The window scrolls a page that is taller than itself, without a scroller of the app.
#[cfg(feature = "commands")]
#[test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn seeded_an_element_below_the_window_reports_when_the_page_scrolls_to_it() {
    let source = r#"component App:
  state log = "none"
  action seen(e: IntersectionObserverEntry):
    log = log + (e.isIntersecting ? " in" : " out")
  view:
    column width=300 height=3000:
      text log
      column width=40 height=20 margin-top=2000 intersect=seen:
        text "Mark"
      text "End" margin-top=900
"#;
    crate::desktop::layers::tests::in_window(
        "worker::tests::intersect::seeded_an_element_below_the_window_reports_when_the_page_scrolls_to_it",
        contract::compile(source).unwrap(),
        async {
            let hand = crate::desktop::layers::tests::Hand::opened("none out").await;
            let log = crate::desktop::layers::tests::labelled(hand.0.upcast_ref(), "none out");
            let page = log.unwrap().ancestor(gtk4::ScrolledWindow::static_type());
            let axis = page.and_downcast::<gtk4::ScrolledWindow>().unwrap();
            let axis = axis.vadjustment();
            axis.set_value(1900.);
            hand.shows("none out in").await;
            axis.set_value(1901.);
            axis.set_value(0.);
            hand.shows("none out in out").await;
            hand.0.close();
        },
    );
}
