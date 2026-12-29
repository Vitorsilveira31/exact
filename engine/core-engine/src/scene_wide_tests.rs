//! Check the applied tables and the retained projection after each edit.
use super::*;
use crate::failure_tests::{Host, Op};
use crate::kept_tests::{booted, present_next, present_one, settle};

/// Press on both hosts, and return what the delta projected, copied and compared, and how many
/// rows it read from the core.
fn compare(delta: &mut Host, whole: &mut Host, step: &'static str) -> [u64; 4] {
    let press = |host: &mut Host| {
        let before = host.engine.table_work().unwrap();
        assert_eq!(host.apply(&Op::Press(step)), "(Queued, Accepted)", "{step}");
        let reads = |host: &Host| {
            let core = host.engine.session.as_ref().unwrap().core();
            core.counters().reader_row_reads
        };
        let read = reads(host);
        let bytes = present_one(host);
        let read = reads(host) - read;
        let after = host.engine.table_work().unwrap();
        let work = [
            after.sites_projected - before.sites_projected,
            after.bytes_copied - before.bytes_copied,
            after.entries_compared - before.entries_compared,
            read,
        ];
        (bytes, work)
    };
    let (bytes, work) = press(delta);
    let (reference, walk) = press(whole);
    let ([projected, copied, ..], [full, walked, ..]) = (work, walk);
    assert_eq!(bytes, reference, "{step}");
    assert_eq!(delta.scene.tables(), whole.scene.tables(), "{step}");
    if cfg!(debug_assertions) {
        if step == "relabel" {
            assert!(
                copied < walked,
                "label edit copied {copied} vs {walked} bytes"
            );
        }
        assert!(
            projected < full,
            "{step} projected {projected} of {full} nodes"
        );
    }
    #[cfg(debug_assertions)]
    crate::work_tests::in_place_equals_rebuild(&mut delta.engine);
    work
}

// Moving just the wrapper changes every snap target inside it.
// In the keyed pair, a positioned descendant can isolate its wrapper’s next sibling.
const PAGER: &str = r#"component App
  state pages = 5
  state wide = false
  state snapping = true
  state pad = 0
  state shown = 0
  state items = ["a", "b", "c", "d"]
  state label = "day"
  state pair = ["plain", "wrap"]
  action more
    pages = pages + 1
  action fewer
    pages = pages - 1
  action toggle
    snapping = !snapping
  action widen
    wide = !wide
  action shift
    pad = pad + 12
  action next
    shown = shown + 1
  action rotate
    items = items.slice(1).concat(items.slice(0, 1))
  action grow
    items = items.concat([`n${items.length}`])
  action swap
    pair = pair.slice(1).concat(pair.slice(0, 1))
  action add
    pair = pair.concat([`p${pair.length}`])
  action relabel
    label = `${label}!`
  action moved(x: number, y: number)
    shown = shown
  action settled
    shown = shown
  view
    column
      button press=more testId="more"
        text "more"
      button press=fewer testId="fewer"
        text "fewer"
      button press=toggle testId="toggle"
        text "Toggle snap"
      button press=widen testId="widen"
        text "widen"
      button press=shift testId="shift"
        text "shift"
      button press=next testId="next"
        text "next"
      button press=rotate testId="rotate"
        text "rotate"
      button press=grow testId="grow"
        text "grow"
      button press=relabel testId="relabel"
        text "relabel"
      button press=swap testId="swap"
        text "swap"
      button press=add testId="add"
        text "add"
      column
        for part in pair key=part
          column width=10 height=10
            if part == "wrap"
              box position="relative" width=10 height=10
      scroll id="pager" testId="pager" overflow-x="auto" overflow-y="hidden" scroll-snap-type=(snapping ? "x mandatory" : "none") width=(wide ? 300 : 200) height=120 scroll=moved scrollend=settled
        row width=(pages * (wide ? 300 : 200) + pad) height=120
          column margin-left=pad height=120
            row height=120
              for i in range(pages) key=i
                column width=(wide ? 300 : 200) height=120 scroll-snap-align="start" opacity=(i == shown ? 1 : 0.6) testId=`page-${i}`
                  text (i == shown ? `${label} ${i} shown` : `${label} ${i}`)
      list id="todo" testId="todo" virtualized=true estimated-item-height=40 height=200
        for row in items key=row
          column height=40
            box reorderFor="todo" width=24 height=24 position="relative" z-index=(row == "a" ? 2 : 1)
            text `${label} ${row}`
"#;

#[test]
fn a_delta_publishes_the_snap_reorder_and_paint_order_rows_of_a_whole_projection() {
    let plan = contract::compile(PAGER).unwrap();
    let mut delta = booted(&plan);
    let mut whole = booted(&plan);
    whole.engine.tests.seed = Seed::FullProjection;
    assert!(delta.engine.view.sites.snap && delta.engine.view.sites.reorder);
    assert_eq!(delta.scene.tables(), whole.scene.tables());
    let steps = [
        "relabel", "swap", "next", "toggle", "shift", "toggle", "widen", "more", "rotate", "add",
        "next", "fewer", "swap", "grow", "shift", "widen", "relabel", "rotate", "fewer", "more",
    ];
    let mut snapping = true;
    for step in steps {
        compare(&mut delta, &mut whole, step);
        if step == "toggle" {
            snapping = !snapping;
        }
        let sides = &delta.scene.tables().sides;
        assert_eq!(!sides.snapports.is_empty(), snapping, "{step}");
        assert_eq!(!sides.snapareas.is_empty(), snapping, "{step}");
        assert!(!sides.reorders.is_empty(), "{step}");
        assert!(!sides.stacking.is_empty(), "{step}");
    }
}

const BARS: &str = r#"routes nav
  home "/"
    detail "/detail"
  notfound
component App
  state reply = "a"
  state heading = "Inbox"
  state feed = true
  state off = false
  action open
    nav = push(nav, "/detail")
  action close
    nav = back(nav)
  action type
    reply = `${reply}b`
  action rename
    heading = `${heading}!`
  action unname
    feed = !feed
  action disable
    off = !off
  view
    main navigationBack="back"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}` navigationBar="auto" navigationScroll="feed"
          header
            button id="back" press=close
              text "Back"
            text heading role="heading" aria-level=1
            button press=type disabled=off
              text "Send"
          list id=(feed ? "feed" : "other") height=300
            for n in range(ROWS) key=n
              text `Note ${n}`
            text reply
          button "Open" press=open disabled=(reply != "a") testId=`open-${e.name}`
          button "Type" press=type testId=`type-${e.name}`
          button "Rename" press=rename testId=`rename-${e.name}`
          button "Unname" press=unname testId=`unname-${e.name}`
          button "Disable" press=disable testId=`disable-${e.name}`
"#;

/// An edit in place reads the bars' own rows: it publishes its row alone, whatever the length
/// of the page, unless a bar shows it.
#[test]
fn an_edit_beside_native_bars_costs_the_same_in_a_page_of_any_length() {
    let work = [40, 400].map(|rows| {
        let plan = contract::compile(&BARS.replace("ROWS", &rows.to_string())).unwrap();
        let (mut delta, mut whole) = (booted(&plan), booted(&plan));
        whole.engine.tests.seed = Seed::FullProjection;
        compare(&mut delta, &mut whole, "open-home");
        let mut bars = delta.scene.tables().sides.chrome.clone();
        for step in ["rename-detail", "unname-detail", "unname-detail"] {
            compare(&mut delta, &mut whole, step);
            let now = delta.scene.tables().sides.chrome.clone();
            assert_ne!(now, bars, "{step}");
            bars = now;
        }
        let items = delta.scene.tables().sides.chrome_items.clone();
        compare(&mut delta, &mut whole, "disable-detail");
        assert_ne!(delta.scene.tables().sides.chrome_items, items);
        let work = compare(&mut delta, &mut whole, "type-detail");
        assert_eq!(delta.scene.tables().sides.chrome, bars);
        // The next bar reads the properties that this edit left behind.
        let props = |h: &Host| {
            let nav = h.engine.view.last.as_ref().unwrap().nav.as_ref().unwrap();
            let props = nav.nodes.values().map(|node| node.props.clone());
            props.collect::<Vec<_>>()
        };
        assert!(props(&delta) == props(&whole));
        work
    });
    assert_eq!(work[0], work[1], "projected, copied, compared and read");
    // A release build counts nothing.
    assert!(work[0][0] > 0 || !cfg!(debug_assertions));
}

/// A caption's alignment also republishes the button around it. Without a router that button can
/// be the visit, and its bar has to stay.
#[test]
fn a_caption_edited_in_a_keyed_button_keeps_its_bar() {
    let plan = contract::compile(
        r#"component App
  state wide = false
  action widen
    wide = !wide
  view
    button press=widen navigationKey="1" testId="widen"
      text "Widen" text-align=(wide ? "right" : "left")
"#,
    )
    .unwrap();
    let viewport = Viewport {
        width: 320.,
        height: 640.,
        font: 16.,
    };
    let inputs = crate::failure_tests::test_host(viewport);
    let links = exact_core_link::dynamic(inputs.column);
    let mut engine = CoreEngine::<true, false, false>::product(&plan, 7, inputs, links).unwrap();
    engine.open("/").unwrap();
    let mut scene = exact_scene::Snapshot::default();
    let mut take = |engine: &mut CoreEngine<true, false, false>| {
        let revision = engine.take_revision().unwrap().unwrap();
        scene.apply(&revision).unwrap();
        let h = revision.header;
        let ack = Acknowledgement::new(h.session, h.revision, h.generation);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
        scene.tables().sides
    };
    let before = take(&mut engine);
    assert_eq!(before.chrome.len(), 1);
    let test_id = "widen".into();
    let Ok(Answered::Node(Some(node))) = engine.sync(Question::Find { test_id }) else {
        panic!("the button")
    };
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    let after = take(&mut engine);
    assert_ne!(after.button_faces, before.button_faces);
    assert_eq!(after.chrome, before.chrome);
}

#[test]
fn settling_a_pager_publishes_only_the_changed_pages() {
    for rows in [16, 128] {
        assert_eq!(page_turns(91, rows), page_turns(181, rows), "{rows} rows");
    }
}

fn page_turns(pages: usize, rows: usize) -> [(u64, u64, u64); 4] {
    let width = pages * 360;
    let source = format!(
        r#"component App:
  state current = 0
  state target = 0
  action position(x: number, y: number):
    target = round(x / 360)
  action commit:
    current = target
  view:
    column:
      text `Page ${{current}}`
      scroll testId="p" width=360 height=440 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll=position scrollend=commit:
        row width={width} height=440 flex-shrink=0:
          for i in range({pages}) key=i:
            column width=360 height=440 flex-shrink=0 scroll-snap-align="start":
              if i >= current - 1 && i <= current + 1:
                for j in range({rows}) key=j:
                  text `Page ${{i}} row ${{j}}`
"#
    );
    let plan = contract::compile(&source).unwrap();
    let mut delta = boot_pager(&plan, pages, Seed::None);
    let mut whole = boot_pager(&plan, pages, Seed::FullProjection);
    ["360", "720", "360", "0"].map(|offset| {
        let before = delta.engine.table_work().unwrap();
        scroll_pager(&mut delta, offset);
        scroll_pager(&mut whole, offset);
        assert_eq!(present_one(&mut delta), present_one(&mut whole));
        let after = delta.engine.table_work().unwrap();
        assert_eq!(delta.scene.tables(), whole.scene.tables());
        assert_eq!(
            delta.engine.view.last.as_ref().unwrap().tables,
            whole.engine.view.last.as_ref().unwrap().tables
        );
        (
            after.sites_projected - before.sites_projected,
            after.bytes_copied - before.bytes_copied,
            after.entries_compared - before.entries_compared,
        )
    })
}

#[test]
fn replacing_a_page_with_stacking_does_not_copy_more_than_a_walk() {
    pager_settles(
        91,
        "i",
        r#"
            if i == current
              for j in range(48) key=j
                text `Row ${j}` opacity=0.8"#,
    );
}

#[test]
fn opacity_swap_does_not_copy_more_than_a_walk() {
    pager_settles(2, "i", " opacity=(i == current ? 1 : 0.6)");
}

#[test]
fn replacing_every_page_does_not_copy_more_than_a_walk() {
    for pages in [2, 91] {
        pager_settles(
            pages,
            "`k${i}-${current}`",
            "\n            text `Page ${i} day ${current}`",
        );
    }
}

fn pager_settles(pages: usize, key: &str, content: &str) {
    let width = pages * 360;
    let source = format!(
        r#"component App
  state current = 0
  state target = 0
  action position(x: number, y: number)
    target = round(x / 360)
  action commit
    current = target
  view
    scroll testId="p" width=360 height=440 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll=position scrollend=commit
      row width={width} height=440 flex-shrink=0
        for i in range({pages}) key={key}
          column width=360 height=440 flex-shrink=0 scroll-snap-align="start"{content}
"#
    );
    let plan = contract::compile(&source).unwrap();
    let mut delta = boot_pager(&plan, pages, Seed::None);
    let mut whole = boot_pager(&plan, pages, Seed::FullProjection);
    let declarations = delta.engine.view.sites.repeated_reads.get();
    for offset in ["360", "0"] {
        let turn = |host: &mut Host| {
            let before = host.engine.table_work().unwrap();
            scroll_pager(host, offset);
            let bytes = present_one(host);
            let after = host.engine.table_work().unwrap();
            (
                bytes,
                after.bytes_copied - before.bytes_copied,
                after.entries_compared - before.entries_compared,
            )
        };
        let (revision, copied, compared) = turn(&mut delta);
        let (full, bytes, entries) = turn(&mut whole);
        assert_eq!(revision, full);
        assert_eq!(delta.scene.tables(), whole.scene.tables());
        assert_eq!(
            delta.engine.view.last.as_ref().unwrap().rows.image(),
            whole.engine.view.last.as_ref().unwrap().rows.image()
        );
        assert!(
            copied <= bytes && compared <= entries,
            "{pages} pages copied {copied} vs {bytes} bytes and compared {compared} vs {entries} entries"
        );
    }
    assert_eq!(delta.engine.view.sites.repeated_reads.get(), declarations);
}

fn boot_pager(plan: &Plan, pages: usize, seed: Seed) -> Host {
    let host = boot_ios(plan, seed);
    assert_eq!(host.scene.tables().sides.snapareas.len(), pages);
    host
}

fn boot_ios(plan: &Plan, seed: Seed) -> Host {
    let mut inputs = crate::failure_tests::test_host(Viewport {
        width: 480.,
        height: 420.,
        font: 16.,
    });
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut engine = CoreEngine::new(plan, 7, inputs).unwrap();
    #[cfg(not(target_os = "android"))]
    engine.set_row_pairs(Some(RowPairConfig::DEFAULT));
    engine.tests.seed = seed;
    engine.open("/").unwrap();
    let mut host = Host {
        engine,
        scene: Default::default(),
        last: None,
    };
    settle(&mut host).unwrap();
    host
}

fn scroll_pager(host: &mut Host, offset: &str) {
    use exact_scene::{Observed, Phase};
    let node = host.node("p");
    let h = host.scene.header;
    let generation = host.scene.item(node).unwrap().node.generation;
    let engine = &mut host.engine;
    for phase in [Phase::Changed, Phase::Completed] {
        let mut record = Observation::new(
            h.session,
            h.revision,
            h.generation,
            node,
            generation,
            1,
            Observed::Scroll as u32,
            phase as u32,
        );
        let value = offset.as_bytes().to_vec();
        record.value_count = value.len() as u32;
        assert_eq!(
            engine.post(Event::Observed { record, value }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), Verdict::Accepted);
    }
}

#[test]
fn clock_and_scrollend_edits_keep_unrelated_page_rows() {
    clock_pager("", "", "");
}

#[test]
fn clock_and_scrollend_edits_keep_unrelated_navigation_rows() {
    clock_pager(
        "routes nav:\n  home \"/\"\n",
        " navigationBack=\"back\"",
        " navigationKey=`${top(nav).id}` navigationBar=\"auto\"",
    );
}

fn clock_pager(routes: &str, root: &str, bar: &str) {
    let mut compared = None;
    for pages in [3, 91] {
        let width = pages * 360;
        let source = format!(
            r#"{routes}component App:
  state ticks = 0
  state page = 0
  state title = 0
  state aligned = true
  action tick:
    ticks = ticks + 1
  action settle:
    page = page + 1
  action rename:
    title = title + 1
  action toggle:
    aligned = !aligned
  task clock when true key=ticks:
    after(1000, tick)
  view:
    main{root}:
      column{bar}:
        header:
          text `Diary ${{title}}` role="heading" aria-level=1
        button "Rename" press=rename testId="rename"
        button "Toggle" press=toggle testId="toggle"
        text `Updated ${{ticks}}s ago, page ${{page}}`
        scroll testId="p" width=360 height=220 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scrollend=settle:
          row width={width} height=220 flex-shrink=0:
            for i in range({pages}) key=i:
              text `Day ${{i}}` width=360 height=220 flex-shrink=0 scroll-snap-align=(i != 0 || aligned ? "start" : "none")
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut delta = boot_pager(&plan, pages, Seed::None);
        let mut whole = boot_pager(&plan, pages, Seed::FullProjection);
        let mut areas = pages;
        for step in ["tick", "toggle", "scrollend", "rename", "tick", "toggle"] {
            let turn = |host: &mut Host| {
                match step {
                    "tick" => {
                        assert_eq!(host.engine.clock_due(Some(1000.)), Some(Verdict::Accepted))
                    }
                    "scrollend" => scroll_pager(host, "360"),
                    button => assert_eq!(host.apply(&Op::Press(button)), "(Queued, Accepted)"),
                }
                present_one(host)
            };
            let before = delta.engine.table_work().unwrap();
            assert_eq!(turn(&mut delta), turn(&mut whole), "{step}");
            let after = delta.engine.table_work().unwrap();
            let tables = delta.scene.tables();
            assert_eq!(tables, whole.scene.tables());
            assert_eq!(
                delta.engine.view.last.as_ref().unwrap().tables,
                whole.engine.view.last.as_ref().unwrap().tables
            );
            if step == "toggle" {
                areas = if areas == pages { pages - 1 } else { pages };
            }
            assert_eq!(tables.sides.snapareas.len(), areas);
            if step == "rename" && !bar.is_empty() {
                assert!(tables
                    .sides
                    .chrome
                    .values()
                    .any(|(_, title)| title == "Diary 1"));
            }
            if matches!(step, "tick" | "scrollend") && cfg!(debug_assertions) {
                let entries = after.entries_compared - before.entries_compared;
                assert_eq!(*compared.get_or_insert(entries), entries, "{pages} pages");
                assert_eq!(after.sites_projected - before.sites_projected, 1);
                assert_eq!(after.bytes_copied, before.bytes_copied);
                assert_eq!(after.acknowledgement_visits, before.acknowledgement_visits);
            }
        }
    }
}

#[test]
fn a_label_edit_can_accompany_a_change_to_snap_padding() {
    let plan = contract::compile(
        r#"component App:
  state wide = false
  action toggle:
    wide = !wide
  view:
    column:
      button "Toggle" testId="toggle" press=toggle
      text (wide ? "Wide" : "Narrow") width=100
      scroll width=200 height=100 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll-padding-left=(wide ? 16 : 8):
        text "Day" width=400 scroll-snap-align="start"
"#).unwrap();
    let mut host = boot_pager(&plan, 1, Seed::None);
    let padding = |host: &Host| {
        host.scene
            .tables()
            .sides
            .snapports
            .values()
            .next()
            .unwrap()
            .0
            .padding_left
    };
    assert_eq!(padding(&host), 8.);
    assert_eq!(host.apply(&Op::Press("toggle")), "(Queued, Accepted)");
    present_one(&mut host);
    assert_eq!(padding(&host), 16.);
}

#[test]
fn a_change_to_snap_spacing_alone_publishes_its_row() {
    let plan = contract::compile(
        r#"component App:
  state port = 8
  state area = 0
  action pad:
    port = port == 8 ? 16 : 8
  action space:
    area = area == 0 ? 5 : 0
  action same:
    port = port
    area = area
  view:
    column:
      button "Pad" testId="pad" press=pad
      button "Space" testId="space" press=space
      button "Same" testId="same" press=same
      scroll width=200 height=100 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll-padding-left=port:
        row width=400 height=100:
          text "One" width=200 flex-shrink=0 scroll-snap-align="start"
          text "Two" width=200 flex-shrink=0 scroll-snap-align="start" scroll-margin-left=area
"#,
    )
    .unwrap();
    let mut delta = boot_pager(&plan, 2, Seed::None);
    let mut whole = boot_pager(&plan, 2, Seed::FullProjection);
    // Where the port rests to show the second page.
    let rest = |host: &Host| {
        let sides = &host.scene.tables().sides;
        let port = sides.snapports.values().next().unwrap().0;
        sides
            .snapareas
            .values()
            .map(|(area, _)| area.x)
            .fold(0., f32::max)
            - port.padding_left
    };
    assert_eq!(rest(&delta), 192.);
    for (step, at) in [
        ("pad", 184.),
        ("space", 179.),
        ("pad", 187.),
        ("space", 192.),
    ] {
        compare(&mut delta, &mut whole, step);
        assert_eq!(rest(&delta), at, "{step}");
        assert_eq!(delta.apply(&Op::Press("same")), "(Queued, Accepted)");
        assert!(delta.engine.take_revision().unwrap().is_none());
    }
    // Two changes before a frame that cancel out show nothing new, and one after them does.
    for step in ["pad", "pad"] {
        assert_eq!(delta.apply(&Op::Press(step)), "(Queued, Accepted)");
    }
    assert!(delta.engine.take_revision().unwrap().is_none());
    compare(&mut delta, &mut whole, "pad");
    assert_eq!(rest(&delta), 184.);
}

#[test]
fn structural_edits_keep_snap_rows_in_scroller_coordinates() {
    for spacing in ["", " scroll-padding-left=inset"] {
        let source = format!(
            r#"component App:
  state expanded = false
  state inset = 0
  state pad = 0
  state active = true
  state centered = false
  action toggle:
    expanded = !expanded
    centered = !centered
  action move:
    expanded = !expanded
    pad = pad + 12
  action space:
    expanded = !expanded
    inset = inset + 7
  action axes:
    expanded = !expanded
    active = !active
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      button "Move" press=move testId="move"
      button "Space" press=space testId="space"
      button "Axes" press=axes testId="axes"
      scroll overflow-x="auto" overflow-y="hidden" width=200 height=100 scroll-snap-type=(active ? "x mandatory" : "none"){spacing}:
        row height=100:
          row width=3600 height=100 flex-shrink=0 margin-left=pad:
            for i in range(16) key=i:
              column width=200 height=100 flex-shrink=0 scroll-snap-align=(i == 0 && centered ? "center" : "start"):
                text `Page ${{i}}`
                if i == 0 && expanded:
                  text "New" scroll-snap-align="end"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut delta = boot_pager(&plan, 16, Seed::None);
        let mut whole = boot_pager(&plan, 16, Seed::FullProjection);
        for step in ["toggle", "move", "axes", "axes", "space", "move", "toggle"] {
            compare(&mut delta, &mut whole, step);
        }
    }
}

const PHOTOS: &str = r#"routes nav
  home "/"
    photo "/photo/:id"
component App
  state photos = [1, 2, 3]
  action show(id: number)
    nav = push(nav, path("photo", `${id}`))
  action close
    nav = back(nav)
  action turn
    photos = [3, 2, 1]
  action lose
    photos = [1, 3]
  view
    main navigationBack="back"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}` navigationSource=(e.name == "photo" ? `photo-${e.params.id}` : "")
          if e.name == "home"
            for n in photos key=n
              box id=`photo-${n}` testId=`photo-${n}` width=10 height=10
          button "Two" press=show(2) testId=`two-${e.name}`
          button "Three" press=show(3) testId=`three-${e.name}`
          button "Turn" press=turn testId=`turn-${e.name}`
          button "Lose" press=lose testId=`lose-${e.name}`
          button "Close" press=close testId=`close-${e.name}`
"#;

/// The photo that each page grows out of, by the photo's `testId`.
fn sources(h: &mut Host) -> Vec<Option<&'static str>> {
    let shown = [1, 2, 3].map(|n| {
        let name = ["photo-1", "photo-2", "photo-3"][n - 1];
        let question = Question::Find {
            test_id: name.into(),
        };
        match h.engine.sync(question) {
            Ok(Answered::Node(Some(node))) => (node, name),
            _ => (0, name),
        }
    });
    let sides = &h.scene.tables().sides;
    let mut entries: Vec<_> = sides.entries.values().map(|(entry, _)| *entry).collect();
    entries.sort_by_key(|entry| entry.stack_order());
    entries
        .iter()
        .map(|entry| {
            let (row, _) = sides.route_sources.get(&u64::from(entry.node))?;
            let photo = shown.iter().find(|(node, _)| *node == row.source);
            Some(photo.expect("a source on a page").1)
        })
        .collect()
}

#[test]
fn a_page_names_its_source_on_the_page_beneath_while_that_is_there() {
    let plan = contract::compile(PHOTOS).unwrap();
    let (mut delta, mut whole) = (booted(&plan), booted(&plan));
    whole.engine.tests.seed = Seed::FullProjection;
    assert_eq!(sources(&mut delta), [None]);
    for (step, expected) in [
        ("two-home", vec![None, Some("photo-2")]),
        ("turn-photo", vec![None, Some("photo-2")]),
        // The third photo is on the first page, which is not beneath the new one.
        ("three-photo", vec![None, Some("photo-2"), None]),
        ("close-photo", vec![None, Some("photo-2")]),
        ("lose-photo", vec![None, None]),
        ("turn-photo", vec![None, Some("photo-2")]),
        ("close-photo", vec![None]),
        ("three-home", vec![None, Some("photo-3")]),
    ] {
        compare(&mut delta, &mut whole, step);
        assert_eq!(sources(&mut delta), expected, "{step}");
    }
    // The address of a photo opens its parent beneath, so Back can return it to its place.
    let mut cold = Host::new(&plan);
    cold.engine.open("/photo/2").unwrap();
    cold.apply(&Op::Present);
    assert_eq!(sources(&mut cold), [None, Some("photo-2")]);
}

#[cfg(exact_route_flights)]
mod shared {
    use super::*;

    /// Photos that share a name with the large one of their page, which may come later, and a second
    /// element that can take a photo's name.
    const SHARED: &str = r#"routes nav
  home "/"
    photo "/photo/:id"
component App
  state photos = [1, 2, 3]
  state loaded = true
  state extra = "-"
  action show(id: number)
    nav = push(nav, path("photo", `${id}`))
  action close
    nav = back(nav)
  action turn
    photos = [3, 2, 1]
  action lose
    photos = [1, 3]
  action load
    loaded = !loaded
  action copy
    extra = "2"
  action rename
    extra = "4"
  action refill
    photos = [1, 2, 3]
    loaded = !loaded
  view
    main navigationBack="back"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}`
          if e.name == "home"
            for n in photos key=n
              box sharedElement=`photo-${n}` testId=`photo-${n}` width=10 height=10
            box sharedElement=`photo-${extra}` testId="extra" width=5 height=5
            text extra
          elif loaded
            box sharedElement=`photo-${e.params.id}` testId=`large-${e.params.id}` width=90 height=90
          button "Two" press=show(2) testId=`two-${e.name}`
          button "Three" press=show(3) testId=`three-${e.name}`
          button "Four" press=show(4) testId=`four-${e.name}`
          button "Turn" press=turn testId=`turn-${e.name}`
          button "Lose" press=lose testId=`lose-${e.name}`
          button "Load" press=load testId=`load-${e.name}`
          button "Copy" press=copy testId=`copy-${e.name}`
          button "Rename" press=rename testId=`rename-${e.name}`
          button "Refill" press=refill testId=`refill-${e.name}`
          button "Close" press=close testId=`close-${e.name}`
"#;

    /// The pairs of shared elements, by `testId`: the one above, then the one it came from.
    fn pairs(h: &mut Host) -> Vec<(&'static str, &'static str)> {
        let mut names = BTreeMap::new();
        for name in [
            "photo-1", "photo-2", "photo-3", "large-2", "large-3", "extra", "large-4",
        ] {
            let question = Question::Find {
                test_id: name.into(),
            };
            if let Ok(Answered::Node(Some(node))) = h.engine.sync(question) {
                names.insert(node, name);
            }
        }
        let tables = h.scene.tables();
        let rows = tables.sides.route_sources.values();
        rows.map(|(row, _)| (names[&row.node], names[&row.source]))
            .collect()
    }

    #[test]
    fn only_pages_in_the_sheet_share_an_element_with_its_first_page() {
        let source = r#"routes nav:
  home "/":
    sheet "/sheet" modal:
      photo "/sheet/photo"
component App:
  action open(url: string):
    nav = push(nav, url)
  view:
    main navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          box sharedElement="photo" width=20 height=20
          if e.name == "home":
            button "Open sheet" press=open("/sheet") testId="open"
          elif e.name == "sheet":
            button "Show photo" press=open("/sheet/photo") testId="show"
"#;
        let plan = contract::compile(source).unwrap();
        let mut host = booted(&plan);
        for (step, expected) in [("open", 0), ("show", 1)] {
            assert_eq!(host.apply(&Op::Press(step)), "(Queued, Accepted)");
            present_one(&mut host);
            assert_eq!(
                host.scene.tables().sides.route_sources.len(),
                expected,
                "{step}"
            );
        }
    }

    #[test]
    fn an_element_names_the_one_that_shares_its_name_on_the_page_beneath() {
        let plan = contract::compile(SHARED).unwrap();
        let (mut delta, mut whole) = (booted(&plan), booted(&plan));
        whole.engine.tests.seed = Seed::FullProjection;
        let two = vec![("large-2", "photo-2")];
        for (step, expected) in [
            ("rename-home", vec![]),
            ("four-home", vec![("large-4", "extra")]),
            ("close-photo", vec![]),
            ("two-home", two.clone()),
            ("turn-photo", two.clone()),
            ("load-photo", vec![]),
            ("load-photo", two.clone()),
            // The page beneath has the name twice.
            ("copy-photo", vec![]),
            ("rename-photo", two.clone()),
            ("lose-photo", vec![]),
            ("load-photo", vec![]),
            // Both elements come with one change.
            ("refill-photo", two.clone()),
            // The third photo is on the first page, which is not beneath the new one.
            ("three-photo", two.clone()),
            ("close-photo", two),
            ("close-photo", vec![]),
        ] {
            compare(&mut delta, &mut whole, step);
            assert_eq!(pairs(&mut delta), expected, "{step}");
        }
    }
}

/// A page with a snap pager and three reorder lists: a plain one, one that shares its items
/// and can be empty, and a grouped one. Its buttons change a row beside, above or inside them. `ROWS` is the length of the page beside them.
const LISTS: &str = r#"component App:
  state note = "a"
  state notes = ["x"]
  state tall = false
  state off = false
  state gone = false
  state pad = 0
  state inset = 0
  state gap = 0
  state snapping = true
  state centered = false
  state pages = 3
  state body = "b"
  state items = ["a", "b", "c"]
  state grown = false
  state named = true
  state gripped = true
  state agents = ["p", "q"]
  state fixed = 0
  state bin = []
  state top = 0
  state lent = true
  action moved(item: string, before: string?, e: ReorderEvent):
    note = item
  action retext:
    note = `${note}!`
  action put:
    notes = notes.concat([`n${notes.length}`])
  action drop:
    notes = notes.slice(1)
  action stretch:
    tall = !tall
  action disable:
    off = !off
  action hide:
    gone = !gone
  action shift:
    pad = 12 - pad
  action space:
    inset = 7 - inset
  action part:
    gap = 5 - gap
  action snap:
    snapping = !snapping
  action align:
    centered = !centered
  action page:
    pages = 7 - pages
  action write:
    body = `${body} b`
  action turn:
    items = items.slice(1).concat(items.slice(0, 1))
  action push:
    items = items.length > 4 ? ["a", "b", "c"] : items.concat([`i${items.length}`])
  action empty:
    items = items.length == 0 ? ["a", "b"] : items.slice(0, 0)
  action grow:
    grown = !grown
  action rename:
    named = !named
  action grip:
    gripped = !gripped
  action enlist:
    agents = agents.length > 3 ? ["p", "q"] : agents.concat([`g${agents.length}`])
  action swap:
    agents = agents.slice(1).concat(agents.slice(0, 1))
  action fix:
    fixed = fixed == 2 ? 0 : fixed + 1
  action clash:
    agents = agents.length == 2 ? ["p", "q", "q"] : ["p", "q"]
  action fill:
    bin = bin.length == 0 ? ["z"] : bin.slice(1)
  action raise:
    top = 9 - top
  action lend:
    lent = !lent
  view:
    column width=300:
BUTTONS      column:
        for n in range(ROWS) key=n:
          text `Row ${n}`
      text note
      column:
        for n in notes key=n:
          row height=20:
            text n
      column padding-top=(tall ? 30 : 10):
        text "Tall"
      column margin-left=pad:
        scroll overflow-x="auto" overflow-y="hidden" width=200 height=100 scroll-snap-type=(snapping ? "x mandatory" : "none")SPACING:
          row height=100:
            row height=100 flex-shrink=0 margin-left=pad:
              for i in range(pages) key=i:
                column width=200 height=100 flex-shrink=0 scroll-snap-align=(i == 0 && centered ? "center" : "start")MARGIN:
                  text body width=60
                  column:
                    text "Foot"
      if lent:
        list id="bin" virtualized=true reorderGroup="board" reorderdrop=moved estimated-item-height=40 height=80 padding-top=top:
          for item in bin key=item:
            column height=40:
              box reorderFor="bin" width=24 height=24
              text item
      column inert=off display=(gone ? "none" : "flex"):
        list id=(named ? "todo" : "other") virtualized=true estimated-item-height=40 height=200:
          for item in items key=item:
            column height=(grown ? 50 : 40):
              if gripped:
                box reorderFor="todo" width=24 height=24
              text `${item} ${body}`
        list id="agents" height=400 listStyle="inset-grouped" reorderdrop=moved:
          section:
            row:
              text body
          section:
            for agent in agents key=agent:
              row height=60:
                box reorderFor="agents" width=44 height=44 touch-action="none" aria-disabled=(fixed == 2 || fixed == 1 && agent == "p")
                text agent
"#;

/// The steps of [`LISTS`]. The first five leave every snap and reorder row as it is.
const STEPS: [&str; 26] = [
    "retext", "put", "drop", "stretch", "write", "disable", "hide", "shift", "space", "part",
    "snap", "align", "page", "turn", "push", "empty", "grow", "rename", "grip", "enlist", "swap",
    "fix", "clash", "fill", "raise", "lend",
];

fn lists(rows: usize, spacing: bool) -> Plan {
    let buttons: String = (STEPS.iter())
        .map(|step| {
            format!("      button press={step} testId=\"{step}\":\n        text \"{step}\"\n")
        })
        .collect();
    let write = |name: &str, value| match spacing {
        true => format!(" scroll-{name}-left={value}"),
        false => String::new(),
    };
    let source = LISTS
        .replace("BUTTONS", &buttons)
        .replace("ROWS", &rows.to_string())
        .replace("SPACING", &write("padding", "inset"))
        .replace("MARGIN", &write("margin", "gap"));
    contract::compile(&source).unwrap()
}

/// Presses one or two random buttons before each frame, on an engine that publishes the
/// changes and on one that walks the whole scene. Returns the first step where they differ.
fn random_steps(seed: u64, stand: bool) -> Option<String> {
    let mut state = seed;
    let mut below = |n| {
        state = (state.wrapping_mul(6_364_136_223_846_793_005)).wrapping_add(1);
        (state >> 33) as usize % n
    };
    let plan = lists(4, seed % 2 == 0);
    let mut delta = boot_ios(&plan, Seed::None);
    let mut whole = boot_ios(&plan, Seed::FullProjection);
    delta.engine.view.sites.defects.stand = stand;
    let mut taken = Vec::new();
    for _ in 0..80 {
        for _ in 0..=below(2) {
            let step = STEPS[below(STEPS.len())];
            taken.push(step);
            for host in [&mut delta, &mut whole] {
                assert_eq!(host.apply(&Op::Press(step)), "(Queued, Accepted)", "{step}");
            }
        }
        let (next, reference) = (present_next(&mut delta), present_next(&mut whole));
        let held = |host: &Host| {
            let last = host.engine.view.last.as_ref().unwrap();
            (last.tables.clone(), last.rows.image())
        };
        if next != reference
            || delta.scene.tables() != whole.scene.tables()
            || held(&delta) != held(&whole)
        {
            return Some(format!("seed {seed}: {taken:?}"));
        }
        taken.push("|");
    }
    None
}

#[test]
// The page has a grouped list with a grip, which AppKit refuses.
#[cfg(not(exact_host_appkit))]
fn random_edits_publish_the_snap_and_reorder_rows_of_a_whole_walk() {
    for seed in 0..12 {
        assert_eq!(random_steps(seed, false), None);
    }
    // Rows that stand whatever changed are seen to be wrong.
    assert!((0..2).all(|seed| random_steps(seed, true).is_some()));
}

/// An empty list that shares its items has a reorder row and no handle. Without a paint order
/// in the app, nothing but its group makes a new one read the page again.
#[test]
fn an_empty_list_with_a_group_publishes_its_reorder_row_when_it_arrives() {
    let plan = contract::compile(
        r#"component App:
  state lent = false
  state bin: string[] = []
  action moved(item: string, before: string?, e: ReorderEvent):
    lent = true
  action lend:
    lent = !lent
  view:
    column width=300:
      button press=lend testId="lend":
        text "Lend"
      for n in range(20) key=n:
        text `Row ${n}`
      if lent:
        list id="bin" virtualized=true reorderGroup="board" reorderdrop=moved estimated-item-height=40 height=80:
          for item in bin key=item:
            column height=40:
              box reorderFor="bin" width=24 height=24
              text item
"#,
    )
    .unwrap();
    let mut delta = boot_ios(&plan, Seed::None);
    let mut whole = boot_ios(&plan, Seed::FullProjection);
    assert!(!delta.engine.view.sites.stacking);
    for rows in [1, 0, 1] {
        compare(&mut delta, &mut whole, "lend");
        assert_eq!(delta.scene.tables().sides.reorders.len(), rows);
    }
}

/// A change that no pager or reorder list reads is published from its own rows, whatever the
/// length of the page. It can move them or change a text inside them. A list whose handles are
/// all disabled stands as well.
#[test]
// The page has a grouped list with a grip, which AppKit refuses.
#[cfg(not(exact_host_appkit))]
fn an_edit_beside_a_pager_and_reorder_lists_costs_the_same_in_a_page_of_any_length() {
    for (spacing, locked) in [(false, false), (true, false), (false, true)] {
        let work = [40, 400].map(|rows| {
            let plan = lists(rows, spacing);
            let mut delta = boot_ios(&plan, Seed::None);
            let mut whole = boot_ios(&plan, Seed::FullProjection);
            for step in ["fix", "fix"].iter().filter(|_| locked) {
                compare(&mut delta, &mut whole, step);
            }
            [0, 1, 2, 3, 4].map(|step| compare(&mut delta, &mut whole, STEPS[step]))
        });
        assert_eq!(work[0], work[1], "projected, copied, compared and read");
        // A release build counts nothing.
        assert!(work[0][0][0] > 0 || !cfg!(debug_assertions));
    }
}

/// Overlapping items, one group to 40 points of height: `order` alone, `z-index` beside it,
/// an absolutely positioned sibling, one grid cell, a level-0 sibling, a plain row under a
/// later sibling, and a block, which has no `order`.
const OVERLAPS: &str = r#"component App
  state on = true
  action flip
    on = !on
  view
    column width=300
      row height=40 padding-left=20
        button testId="a" press=flip width=60 height=40 margin-left=-20 order=(on ? 1 : 0)
          text "a"
        button testId="b" press=flip width=60 height=40 margin-left=-20
          text "b"
        button testId="c" press=flip width=60 height=40 margin-left=-20 order=(on ? -1 : 0)
          text "c"
      row height=40 padding-left=20
        button testId="d" press=flip width=60 height=40 margin-left=-20 order=1
          text "d"
        button testId="e" press=flip width=60 height=40 margin-left=-20 z-index=1
          text "e"
      row height=40 position="relative"
        button testId="f" press=flip position="absolute" left=30 top=0 width=60 height=40 order=2
          text "f"
        button testId="g" press=flip position="relative" width=60 height=40 order=1
          text "g"
      view display="grid" height=40 grid-template-columns="60px" grid-template-rows="40px"
        button testId="h" press=flip width=60 height=40 grid-column=1 grid-row=1 order=(on ? 1 : 0)
          text "h"
        button testId="i" press=flip width=60 height=40 grid-column=1 grid-row=1
          text "i"
      row height=40
        button testId="j" press=flip width=60 height=40 order=1
          text "j"
        button testId="k" press=flip width=60 height=40 position="relative" left=30
          text "k"
      row height=40
        button testId="l" press=flip width=60 height=40 order=(on ? 2 : 0)
          text "l"
      button testId="m" press=flip width=60 height=40 margin-top=-20
        text "m"
      view
        button testId="n" press=flip width=60 height=40 position="relative" order=1
          text "n"
        button testId="o" press=flip width=60 height=40 position="relative" margin-top=-20
          text "o"
"#;

/// The two buttons at a point of [`OVERLAPS`], the lower one first, as it starts and after a
/// press. Chromium's `elementFromPoint` gives the same top ones for its web publication.
const PAIRS: [(f32, f32, [[&str; 2]; 2]); 8] = [
    (45., 20., [["c", "b"], ["a", "b"]]),
    (85., 20., [["b", "a"], ["b", "c"]]),
    (45., 60., [["d", "e"]; 2]),
    (45., 100., [["f", "g"]; 2]),
    (30., 140., [["i", "h"], ["h", "i"]]),
    (75., 180., [["j", "k"]; 2]),
    (30., 230., [["l", "m"]; 2]),
    (30., 290., [["n", "o"]; 2]),
];

#[test]
fn a_later_order_paints_on_top_and_takes_the_touch() {
    let plan = contract::compile(OVERLAPS).unwrap();
    let mut delta = booted(&plan);
    let mut whole = booted(&plan);
    whole.engine.tests.seed = Seed::FullProjection;
    let reading = delta.scene.all_reading_order();
    for step in 0..3 {
        if step != 0 {
            compare(&mut delta, &mut whole, "a");
        }
        let painted = delta.scene.paint_order();
        let place = |id: u32| painted.iter().position(|&n| n == id).unwrap();
        for (x, y, pairs) in PAIRS {
            let [under, top] = pairs[step % 2].map(|name| delta.node(name));
            assert!(place(under) < place(top), "{x},{y} at step {step}");
            let hit = delta.scene.hit(x, y, &|_| (0., 0.));
            assert_eq!(hit, Some(top), "{x},{y} at step {step}");
        }
        assert_eq!(delta.scene.all_reading_order(), reading, "step {step}");
    }
    // UIKit draws no view for a plain box. A row whose items have ranks keeps one.
    let l = delta.node("l");
    let row = delta.scene.parent(l).unwrap();
    let (row, _) = delta.scene.row::<exact_scene::PaintOrder>(row).unwrap();
    assert_eq!((row.rank, row.isolated), (0, 1));
}

#[test]
fn changing_header_coverage_ranks_only_the_settled_scene() {
    let source = r#"routes nav
  home "/"
component App
  state shown = true
  state front = false
  action change
    shown = !shown
    front = !front
  action raise
    front = !front
  view
    main navigationKey=`${top(nav).id}`
      for entry in stack(nav) key=entry.id
        column navigationKey=`${entry.id}` navigationBar=(shown ? "auto" : "none")
          header
            text "Inbox" role="heading" aria-level=1
          button "Change" testId="change" press=change
          button "Raise" testId="raise" press=raise
          column height=60 position="relative"
            view position="absolute" width=60 height=60 z-index=(front ? 3 : 0)
            view position="absolute" width=60 height=60 z-index=1
          column
            for i in range(ROWS) key=i
              view width=80 height=20 position="relative" z-index=1
"#;
    let extra = [8, 64].map(|rows| {
        let plan = contract::compile(&source.replace("ROWS", &rows.to_string())).unwrap();
        let (mut delta, mut whole) = (booted(&plan), booted(&plan));
        whole.engine.tests.seed = Seed::FullProjection;
        let change = compare(&mut delta, &mut whole, "change");
        assert!(delta.scene.tables().sides.covered.is_empty());
        let raise = compare(&mut delta, &mut whole, "raise");
        let restore = compare(&mut delta, &mut whole, "change");
        assert_eq!(delta.scene.tables().sides.covered.len(), 1);
        [change[2].abs_diff(raise[2]), restore[2].abs_diff(raise[2])]
    });
    // Retrying layout must not add another comparison for every sibling.
    assert_eq!(extra[0], extra[1]);
}
