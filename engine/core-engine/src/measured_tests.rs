//! What an action reads of a scroller and of a range of text.
use super::*;
use crate::failure_tests::{Host, Op};
use exact_core_plan::{native_tables::NativeTables, StyleColumn};
use exact_engine_api::{ScrollMeasurement, ScrollMotion};
use exact_scene::Snapshot;

pub(crate) fn open(source: &str) -> Host {
    open_column(source, cfg!(exact_host_appkit))
}

fn open_column(source: &str, mac: bool) -> Host {
    let viewport = Viewport {
        width: 320.,
        height: 640.,
        font: 16.,
    };
    let mut inputs = crate::failure_tests::test_host(viewport);
    inputs.column = match mac {
        true => StyleColumn::Mac,
        false => StyleColumn::Ios,
    };
    let mut links = exact_core_link::dynamic(inputs.column);
    links.native = Some(&NativeTables::UIKIT_TEST).filter(|_| !mac);
    let plan = contract::compile(source).unwrap();
    let mut host = Host {
        engine: CoreEngine::selected(&plan, 7, inputs, links).unwrap(),
        scene: Snapshot::default(),
        last: None,
    };
    host.engine.open("/").unwrap();
    host.apply(&Op::Present);
    host
}

#[cfg(target_os = "macos")]
#[test]
fn tiled_scrollbars_resize_the_content_without_resizing_the_pane() {
    for width in [420, 900] {
        for child in ["", "width=1200"] {
            let mut host = open_column(&format!(
                "component App\n  view\n    scroll testId=\"pane\" width={width} height=200 overflow=\"auto\"\n      column testId=\"body\" height=800 flex-shrink=0 {child}\n"
            ), true);
            let body = host.node("body");
            let node = host.node("pane");
            let owner = exact_engine_api::ContentOwnerId {
                node,
                generation: host.scene.item(node).unwrap().node.generation,
            };
            assert!(host.engine.next_scroll_geometry(&mut 0).is_none());
            for gutters in [[34, 34], [34, 0], [0, 0]] {
                let sample = ScrollMeasurement {
                    gutters,
                    ..Default::default()
                };
                let revision = host.scene.header.revision;
                assert_eq!(
                    host.engine
                        .update_scroll_geometry(revision, owner, Some(sample)),
                    Verdict::Accepted
                );
                host.apply(&Op::Present);
                let expected = width as f32 - f32::from(gutters[0]) / 2.;
                assert_eq!(
                    host.scene.item(owner.node).unwrap().node.width,
                    width as f32
                );
                assert_eq!(
                    host.scene.item(body).unwrap().node.width,
                    if child.is_empty() { expected } else { 1200. }
                );
                let clip = host.scene.row::<exact_scene::ClipRect>(node).unwrap().0;
                assert_eq!(
                    (clip.width, clip.height),
                    (expected, 200. - f32::from(gutters[1]) * 0.5)
                );
                let extent = host.scene.row::<exact_scene::ScrollExtent>(node).unwrap().0;
                assert_eq!(extent.width, if child.is_empty() { 0. } else { 1200. });
                assert_eq!(extent.height, 800.);
                let revision = host.scene.header.revision;
                assert_eq!(
                    host.engine
                        .update_scroll_geometry(revision, owner, Some(sample)),
                    Verdict::Idle
                );
            }
        }
    }
}

fn read(host: &mut Host) -> String {
    assert_eq!(host.apply(&Op::Press("look")), "(Queued, Accepted)");
    host.apply(&Op::Present);
    let seen = host.engine.slot_by_name("seen").and_then(Value::as_str);
    seen.expect("a text state").to_owned()
}

fn metrics(id: &str, view: &str) -> Host {
    open(&format!(
        "component App:\n  state seen = \"\"\n  action look:\n    \
         seen = (match scrollMetrics(\"{id}\") {{ case some(m) => `${{m.scrollLeft}},${{m.scrollTop}} \
         ${{m.scrollWidth}}x${{m.scrollHeight}} ${{m.clientWidth}}x${{m.clientHeight}}`, \
         case none => \"none\" }})\n  view:\n    column width=200:\n      \
         button \"Look\" testId=\"look\" press=look\n{view}"
    ))
}

fn scroll(host: &mut Host, offset: f64) {
    let event = Event::Scroll {
        node: host.node("s"),
        motion: ScrollMotion::Offset(offset),
        position: None,
    };
    assert_eq!(host.engine.post(event), Verdict::Queued);
    assert_eq!(host.engine.run(), Verdict::Accepted);
}

/// The report of a host's scroll view, whose range its bars extend.
fn scroll_within(host: &mut Host, offset: f64, maximum: f64) {
    report_clip(host, "s", offset, maximum);
}

fn report_clip(host: &mut Host, list: &str, offset: f64, maximum: f64) {
    let node = host.node(list);
    let value = format!("{offset}/{maximum}").into_bytes();
    let header = host.scene.header;
    let record = exact_scene::Observation {
        session: header.session,
        generation: header.generation,
        revision: header.revision,
        node,
        node_generation: host.scene.item(node).unwrap().node.generation,
        kind: exact_scene::Observed::Scroll as u32,
        phase: exact_scene::Phase::Changed as u32,
        value_count: value.len() as u32,
        ..Default::default()
    };
    let event = Event::Observed { record, value };
    assert_eq!(host.engine.post(event), Verdict::Queued);
    assert_eq!(host.engine.run(), Verdict::Accepted);
}

/// Report the insets of the first scroller, as a host does after it lays out.
fn cover(host: &mut Host, [top, bottom]: [f32; 2]) {
    let revision = host.scene.header.revision;
    let (owner, fields) = host.engine.next_scroll_geometry(&mut 0).unwrap();
    assert_eq!(fields, 1);
    let sample = ScrollMeasurement {
        adjusted: SafeAreaInsets {
            top,
            bottom,
            ..Default::default()
        },
        ..Default::default()
    };
    // Nothing on the screen changes with the insets alone.
    let told = host
        .engine
        .update_scroll_geometry(revision, owner, Some(sample));
    assert_eq!(told, Verdict::Idle);
    let mut cursor = 0;
    let known = host.engine.next_acknowledged_scroll_geometry(&mut cursor);
    assert_eq!(known, Some((owner, 1, Some(sample))));
    assert!(host.engine.next_scroll_geometry(&mut cursor).is_none());
}

#[test]
fn scroll_metrics_count_like_a_browser() {
    let tall = "      scroll id=\"s\" testId=\"s\" height=100 padding=5 border=\"2px solid black\":\n        \
                column height=300\n";
    let mut host = metrics("s", tall);
    assert_eq!(read(&mut host), "0,0 196x310 196x110");
    scroll(&mut host, 60.25);
    assert_eq!(read(&mut host), "0,60.25 196x310 196x110");
    // A device rounds the end of its travel to its own pixels.
    scroll(&mut host, 199.7);
    assert_eq!(read(&mut host), "0,200 196x310 196x110");

    let row = |kind: &str, style: &str| {
        format!(
            "      {kind} id=\"s\" testId=\"s\" height=50 {style}:\n        \
             column width=320 height=50 flex-shrink=0\n"
        )
    };
    let across = "overflow-x=\"auto\" overflow-y=\"hidden\"";
    let mut host = metrics("s", &row("scroll", across));
    scroll(&mut host, 20.);
    assert_eq!(read(&mut host), "20,0 320x50 200x50");
    // This one may move both ways, but it holds nothing below.
    let mut host = metrics("s", &row("scroll", "overflow=\"auto\""));
    scroll_within(&mut host, 20., 120.);
    assert_eq!(read(&mut host), "20,0 320x50 200x50");
    // Android sends the offset alone.
    scroll(&mut host, 50.);
    assert_eq!(read(&mut host), "50,0 320x50 200x50");
    let mut host = metrics("s", &row("scroll", "overflow=\"auto\" direction=\"rtl\""));
    assert_eq!(read(&mut host), "0,0 320x50 200x50");
    scroll(&mut host, 100.);
    assert_eq!(read(&mut host), "-20,0 320x50 200x50");
    scroll(&mut host, 0.);
    assert_eq!(read(&mut host), "-120,0 320x50 200x50");
    let mut host = metrics(
        "s",
        &row("scroll", "overflow=\"auto\" flex-direction=\"row\"")
            .replace("width=320 height=50", "width=100 height=320"),
    );
    scroll(&mut host, 30.);
    assert_eq!(read(&mut host), "0,30 200x320 200x50");
    let rtl = "overflow-x=\"auto\" overflow-y=\"hidden\" direction=\"rtl\"";
    let mut host = metrics("s", &row("scroll", rtl));
    assert_eq!(read(&mut host), "0,0 320x50 200x50");
    // A host counts from the left edge, where this content ends.
    scroll(&mut host, 100.);
    assert_eq!(read(&mut host), "-20,0 320x50 200x50");
    scroll(&mut host, 0.);
    assert_eq!(read(&mut host), "-120,0 320x50 200x50");
    // No host scrolls this box, so it stays at its start.
    let mut host = metrics("s", &row("row", rtl));
    assert_eq!(read(&mut host), "0,0 320x50 200x50");
    // Nobody can scroll this box, but a browser still says how much it hides.
    let mut host = metrics("s", &row("row", "overflow=\"hidden\""));
    assert_eq!(read(&mut host), "0,0 320x50 200x50");
    let mut host = metrics("s", &row("row", ""));
    assert_eq!(read(&mut host), "none");
    let mut host = metrics("absent", tall);
    assert_eq!(read(&mut host), "none");
}

/// A `scroll` or `scrollend` action does not change what a scroller answers, and it hears the
/// same numbers. AppKit sends the axis that `ScrollExtent::report_axis` names instead.
#[cfg(not(exact_host_appkit))]
#[test]
fn an_observed_scroller_reports_the_way_its_content_overflows() {
    let open = |style: &str| {
        open(&format!(
            r#"component App:
  state seen = ""
  state heard = ""
  action moved(x: number, y: number, e: ScrollEvent):
    heard = `${{x}},${{y}} ${{e.scrollWidth}}x${{e.scrollHeight}} ${{e.clientWidth}}x${{e.clientHeight}}`
  action look:
    seen = (match scrollMetrics("s") {{ case some(m) => `${{m.scrollLeft}},${{m.scrollTop}} ${{m.scrollWidth}}x${{m.scrollHeight}} ${{m.clientWidth}}x${{m.clientHeight}}`, case none => "none" }})
  view:
    column width=200:
      button "Look" testId="look" press=look
      scroll id="s" testId="s" height=50 overflow="auto" {style}:
        column width=320 height=50 flex-shrink=0
"#
        ))
    };
    for (direction, start, moved) in [("ltr", 0., "50,0"), ("rtl", 120., "-70,0")] {
        let mut host = open(&format!("direction=\"{direction}\" scroll=moved"));
        let node = host.node("s");
        assert!(host.engine.reports_scroll_x(node));
        assert_eq!(read(&mut host), "0,0 320x50 200x50");
        scroll_within(&mut host, 50., 120.);
        let moved = format!("{moved} 320x50 200x50");
        let heard = host.engine.slot_by_name("heard").and_then(Value::as_str);
        assert_eq!(heard, Some(&*moved));
        assert_eq!(read(&mut host), moved);
        scroll_within(&mut host, start, 120.);
        assert_eq!(read(&mut host), "0,0 320x50 200x50");
    }
}

#[test]
fn bars_of_the_host_leave_less_room_and_add_no_content() {
    let scroller = |height: u32| {
        format!(
            "      scroll id=\"s\" testId=\"s\" height=100 padding=5:\n        \
             column height={height}\n"
        )
    };
    let mut host = metrics("s", &scroller(300));
    cover(&mut host, [30., 10.]);
    assert_eq!(read(&mut host), "0,0 200x310 200x70");
    // The host scrolls farther by what its bars cover.
    scroll_within(&mut host, 240., 240.);
    assert_eq!(read(&mut host), "0,240 200x310 200x70");
    cover(&mut host, [0., 0.]);
    assert_eq!(read(&mut host), "0,200 200x310 200x110");

    // This content fits the box, but not the part that the bars leave.
    let mut host = metrics("s", &scroller(70));
    assert_eq!(read(&mut host), "0,0 200x110 200x110");
    cover(&mut host, [30., 10.]);
    assert_eq!(read(&mut host), "0,0 200x80 200x70");
    let mut host = metrics("s", &scroller(20));
    cover(&mut host, [30., 10.]);
    assert_eq!(read(&mut host), "0,0 200x70 200x70");
}

#[test]
fn a_plain_list_reads_the_corrected_offset_after_layout() {
    let mut host = open(
        r#"component App:
  state grown = false
  state seen = ""
  action grow:
    grown = true
  action look:
    seen = (match scrollMetrics("s") { case some(m) => `${m.scrollTop}`, case none => "none" })
  view:
    column:
      button "Grow" testId="grow" press=grow
      button "Read" testId="look" press=look
      list id="s" testId="s" height=200 virtualized=false listStyle="none":
        column height=320
        if grown:
          column height=20
        column height=60
        column height=500
"#,
    );
    scroll_within(&mut host, 310., 680.);
    assert_eq!(read(&mut host), "310");
    assert_eq!(host.apply(&Op::Press("grow")), "(Queued, Accepted)");
    host.apply(&Op::Present);
    scroll_within(&mut host, 330., 700.);
    assert_eq!(read(&mut host), "330");
}

#[test]
fn a_virtual_list_answers_with_its_whole_height() {
    let list = "      list id=\"s\" testId=\"s\" height=100 virtualized=true estimated-item-height=20:\n        \
                for n in range(500) key=n:\n          column height=20\n";
    let mut host = metrics("s", list);
    assert_eq!(read(&mut host), "0,0 200x10000 200x100");
    scroll(&mut host, 4000.);
    host.apply(&Op::Present);
    assert_eq!(read(&mut host), "0,4000 200x10000 200x100");

    // Nothing listens to this list, and the host scrolls it farther by what its bars cover.
    let mut host = metrics("s", list);
    cover(&mut host, [30., 10.]);
    assert_eq!(read(&mut host), "0,0 200x10000 200x60");
    scroll_within(&mut host, 9940., 9940.);
    host.apply(&Op::Present);
    assert_eq!(read(&mut host), "0,9940 200x10000 200x60");
    // These rows fit the box, but not the part that the bars leave.
    let mut host = metrics("s", &list.replace("500", "4"));
    cover(&mut host, [30., 10.]);
    assert_eq!(read(&mut host), "0,0 200x80 200x60");
}

#[test]
fn a_range_is_read_from_the_field_that_shows_the_id() {
    use core::cell::RefCell;
    use exact_core_plan::RangeReader;
    use std::rc::Rc;
    let mut host = open(
        r#"component App:
  state seen = ""
  state start = 1
  state end = 3
  state name = "draft"
  action look:
    let r = rangeFrame(name, start, end)
    seen = `${r.x},${r.y} ${r.width}x${r.height} ${r.unavailable}`
  action far:
    end = 2.9
  action back:
    start = 4
  action below:
    start = -0.5
  action box:
    name = "box"
    start = 0
  view:
    column:
      input id="draft" testId="draft" value="a🌊z" aria-label="Draft"
      column id="box"
      button "Look" testId="look" press=look
      button "Far" testId="far" press=far
      button "Back" testId="back" press=back
      button "Below" testId="below" press=below
      button "Box" testId="box" press=box
"#,
    );
    // An app on a host that reads no field gets no guess.
    assert_eq!(read(&mut host), "0,0 0x0 true");
    let asked = Rc::new(RefCell::new(Vec::new()));
    let log = asked.clone();
    let reader: RangeReader = Rc::new(move |field, range| {
        log.borrow_mut().push((field, range));
        (range[1] < 9).then_some([4., 2., 12.5, 18.])
    });
    host.engine.read_ranges(reader);
    assert_eq!(read(&mut host), "4,2 12.5x18 false");
    let node = host.node("draft");
    let field = [node, host.scene.item(node).unwrap().node.generation];
    let press = |host: &mut Host, name: &'static str| {
        assert_eq!(host.apply(&Op::Press(name)), "(Queued, Accepted)");
        host.apply(&Op::Present);
        (read(host), core::mem::take(&mut *asked.borrow_mut()))
    };
    let answer = "4,2 12.5x18 false".to_owned();
    let none = || "0,0 0x0 true".to_owned();
    assert_eq!(
        press(&mut host, "far"),
        (answer, vec![(field, [1, 3]), (field, [1, 2])])
    );
    for wrong in ["back", "below", "box"] {
        assert_eq!(press(&mut host, wrong), (none(), vec![]), "{wrong}");
    }
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_late_clip_report_keeps_the_requested_row_mounted_until_publication() {
    let mut host = open(
        r#"component App
  state last = 0
  action moved(x: number, y: number)
    last = y
  action center
    scrollIntoView("inbox", 33, block="center")
  view
    column
      button "Center" testId="center" press=center
      list id="inbox" testId="s" listStyle="none" virtualized=true width=320 height=200 estimated-item-height=40 scroll=moved
        for i in range(100) key=i
          view height=40 testId=`row-${i}`
            text `Row ${i}`
"#,
    );
    scroll_within(&mut host, 2468., 3800.);
    host.apply(&Op::Present);
    assert_eq!(host.apply(&Op::Press("center")), "(Queued, Accepted)");
    // The worker drains both inputs before it can publish the new window.
    scroll_within(&mut host, 2428., 3800.);
    assert_eq!(
        host.engine.slot_by_name("last"),
        Some(&Value::Number(2428.))
    );
    host.apply(&Op::Take);
    let ack = host.last.take().unwrap();
    let commands = host.engine.take_frame_reveals(ack);
    let [HostCommand::Reveal(node, RevealPosition::Align { block: 1, .. })] = commands.as_slice()
    else {
        panic!("missing center command: {commands:?}");
    };
    let row = host.node("row-33");
    assert_eq!(host.scene.parent(row), Some(*node));
    assert_eq!(host.engine.acknowledge(ack), Verdict::Accepted);
    scroll_within(&mut host, 1240., 3800.);
    assert_eq!(
        host.engine.slot_by_name("last"),
        Some(&Value::Number(1240.))
    );
    scroll_within(&mut host, 3600., 3800.);
    host.apply(&Op::Present);
    host.node("row-90");
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_reveal_holds_prefetch_only_for_its_own_list() {
    let mut host = open(
        r#"component App
  action jump
    scrollIntoView("inbox", 33)
  view
    column
      button "Jump" testId="jump" press=jump
      list id="inbox" testId="inbox" listStyle="none" virtualized=true width=320 height=200 estimated-item-height=40
        for i in range(100) key=i
          view height=40 testId=`inbox-${i}`
            text `Row ${i}`
      list testId="archive" listStyle="none" virtualized=true width=320 height=200 estimated-item-height=40
        for i in range(100) key=i
          view height=40 testId=`archive-${i}`
            text `Row ${i}`
"#,
    );
    assert_eq!(host.apply(&Op::Press("jump")), "(Queued, Accepted)");
    for list in ["inbox", "archive"] {
        report_clip(&mut host, list, 3600., 3800.);
    }
    host.apply(&Op::Present);
    host.node("inbox-33");
    host.node("archive-90");
}
