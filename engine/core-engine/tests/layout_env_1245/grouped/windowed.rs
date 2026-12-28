use super::*;
use exact_engine_api::{Event, ScrollMotion};

const DIARY: &str = include_str!("diary.contract");

fn open(source: &str) -> (CoreEngine, Snapshot) {
    let engine = uikit(&compile(source), host(sample_at(390., 800.).viewport()));
    started(engine)
}

fn open_in(column: Column, source: &str) -> (CoreEngine, Snapshot) {
    open_plan_in(column, &compile(source))
}

fn open_plan_in(column: Column, plan: &Plan) -> (CoreEngine, Snapshot) {
    let mut inputs = host(sample_at(390., 800.).viewport());
    inputs.column = column;
    // Products resolve platform metrics separately from literal styles.
    let links = exact_core_link::DYNAMIC.in_column(column);
    started(CoreEngine::selected(plan, 1, inputs, links).unwrap())
}

pub(super) fn started(mut engine: CoreEngine) -> (CoreEngine, Snapshot) {
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    (engine, scene)
}

pub(super) fn send(engine: &mut CoreEngine, scene: &mut Snapshot, event: Event) {
    assert_eq!(engine.post(event), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    sync_snapshot(engine, scene);
}

pub(super) fn extent(engine: &mut CoreEngine, scene: &Snapshot) -> f32 {
    let list = node_id(engine, "days");
    scene
        .row::<exact_scene::ScrollExtent>(list)
        .unwrap()
        .0
        .height
}

pub(super) fn frame(engine: &mut CoreEngine, scene: &Snapshot, name: &str) -> (f32, f32, f32, f32) {
    let id = node_id(engine, name);
    frame_of(engine, scene, id)
}

fn frame_of(engine: &mut CoreEngine, scene: &Snapshot, mut id: u32) -> (f32, f32, f32, f32) {
    let list = node_id(engine, "days");
    let node = scene.item(id).unwrap().node;
    let (mut x, mut y) = (0., 0.);
    // A window slot can introduce another parent between the section and list.
    while id != list {
        let part = scene.item(id).unwrap().node;
        x += part.x;
        y += part.y;
        id = scene.parent(id).unwrap();
    }
    (x, y, node.width, node.height)
}

#[test]
fn grouped_window_keeps_the_same_card_edges_and_row_positions_as_the_full_list() {
    for style in ["inset-grouped", "inset-grouped compact", "grouped", "plain"] {
        let source = DIARY.replace("inset-grouped", style);
        let (mut whole, all) = open(&source.replace(" virtualized=true", ""));
        let (mut engine, mut scene) = open(&source);
        let end = extent(&mut whole, &all) - 600.;
        let mut offset = 0.;
        loop {
            let mut count = 0;
            for s in 0..8 {
                let section = format!("section-{s}");
                let expected = frame(&mut whole, &all, &section);
                let test_id = section.clone();
                if let Answered::Node(None) = engine.sync(Question::Find { test_id }).unwrap() {
                    let (_, y, _, height) = expected;
                    assert!(
                        y >= offset + 600. || y + height <= offset,
                        "missing {style} {section} at {offset}"
                    );
                    continue;
                }
                count += 1;
                let actual = frame(&mut engine, &scene, &section);
                assert_eq!(actual, expected, "{style} {offset} {section}");
                for r in [0, 11] {
                    let row = format!("row-{s}-{r}");
                    assert_eq!(
                        frame(&mut engine, &scene, &row),
                        frame(&mut whole, &all, &row)
                    );
                    assert_eq!(
                        node_text(&mut engine, &scene, &format!("title-{s}-{r}")),
                        format!("Day 0 item {s}.{r}")
                    );
                }
            }
            assert!((1..8).contains(&count), "{style} {offset} {count}");
            if offset == end {
                break;
            }
            offset = (offset + 400.).min(end);
            let node = node_id(&mut engine, "days");
            send(
                &mut engine,
                &mut scene,
                Event::Scroll {
                    node,
                    motion: ScrollMotion::Offset(offset.into()),
                    position: None,
                },
            );
        }
        assert_eq!(extent(&mut engine, &scene), end + 600., "{style}");
        let node = node_id(&mut engine, "next");
        send(&mut engine, &mut scene, Event::Press { node });
        assert_eq!(
            node_text(&mut engine, &scene, "title-0-0"),
            "Day 1 item 0.0"
        );
        assert!(matches!(
            engine.sync(Question::Find {
                test_id: "title-7-11".into()
            }),
            Ok(Answered::Node(None))
        ));
    }
}

#[test]
fn a_tall_section_shows_the_card_and_the_rows_of_the_full_list() {
    let styles = ["inset-grouped", "grouped", "plain"];
    for (i, style) in styles.into_iter().cycle().take(9).enumerate() {
        let column = [Column::Ios, Column::Mac, Column::Web][i / 3];
        let source = DIARY
            .replace("inset-grouped", style)
            .replace("range(8)", "range(3)")
            .replace("range(12)", "range(90)");
        let (mut whole, all) = open_in(column, &source.replace(" virtualized=true", ""));
        let (mut engine, mut scene) = open_in(column, &source);
        let end = extent(&mut whole, &all) - 600.;
        let mut offset = 0.;
        loop {
            let node = node_id(&mut engine, "days");
            let scroll = Event::Scroll {
                node,
                motion: ScrollMotion::Offset(offset.into()),
                position: None,
            };
            send(&mut engine, &mut scene, scroll);
            let mut built = 0;
            for (s, r) in (0..3).flat_map(|s| (0..90).map(move |r| (s, r))) {
                let test_id = format!("row-{s}-{r}");
                let expected = frame(&mut whole, &all, &test_id);
                let find = Question::Find {
                    test_id: test_id.clone(),
                };
                let Answered::Node(Some(id)) = engine.sync(find).unwrap() else {
                    let (_, y, _, height) = expected;
                    assert!(
                        y >= offset + 600. || y + height <= offset,
                        "missing {style} {test_id} at {offset}"
                    );
                    continue;
                };
                built += 1;
                assert_eq!(frame_of(&mut engine, &scene, id), expected, "{test_id}");
                // The card that draws the corners keeps the edges of every row.
                let card = scene.parent(id).unwrap();
                let full = node_id(&mut whole, &test_id);
                let full = all.parent(full).unwrap();
                assert_eq!(
                    frame_of(&mut engine, &scene, card),
                    frame_of(&mut whole, &all, full),
                    "{style} card {s} at {offset}"
                );
            }
            assert!((11..45).contains(&built), "{style} {offset} {built}");
            if offset == end {
                break;
            }
            offset = (offset + 430.).min(end);
        }
        assert_eq!(extent(&mut engine, &scene), end + 600., "{style}");
    }
}

#[test]
fn a_section_with_one_row_in_its_port_is_as_tall_as_in_the_full_list() {
    for column in [Column::Ios, Column::Mac, Column::Web] {
        let source = DIARY
            .replace("range(8)", "range(30)")
            .replace("range(12)", "range(20)")
            .replace("min-height=60", "min-height=6000");
        let (mut whole, all) = open_in(column, &source.replace(" virtualized=true", ""));
        let height = frame(&mut whole, &all, "section-20").3;
        let estimate = format!("virtualized=true estimated-item-height={height}");
        let source = source.replace("virtualized=true", &estimate);
        let (mut engine, mut scene) = open_in(column, &source);
        let node = node_id(&mut engine, "days");
        let scroll = |engine: &mut CoreEngine, scene: &mut Snapshot, offset: f32| {
            let motion = ScrollMotion::Offset(offset.into());
            let position = None;
            let scroll = Event::Scroll {
                node,
                motion,
                position,
            };
            send(engine, scene, scroll);
        };
        // The first report gives the list the height of a row.
        scroll(&mut engine, &mut scene, 10.);
        // The first row of one section, and then the last row of the next. Neither section has
        // been in the scene.
        for (section, bottom) in [("section-20", false), ("section-21", true)] {
            let y = frame(&mut whole, &all, section).1;
            let offset = if bottom { y + height - 900. } else { y + 300. };
            scroll(&mut engine, &mut scene, offset);
            let row = |r| Question::Find {
                test_id: section.replace("section", "row") + r,
            };
            let rows = ["-0", "-1", "-18", "-19"].map(|r| engine.sync(row(r)).unwrap());
            let built = rows.map(|row| row != Answered::Node(None));
            assert_eq!(
                built,
                [!bottom, false, false, bottom],
                "{column:?} {section}"
            );
            let height_here = frame(&mut engine, &scene, section).3;
            assert_eq!(height_here, height, "{column:?} {section}");
        }
    }
}

#[test]
fn a_row_key_belongs_to_its_section_when_items_move() {
    let (mut engine, mut scene) = open(
        r#"
component App:
  state items = ["a", "b"]
  action swap:
    items = ["b", "a"]
  view:
    column:
      button "Swap" testId="swap" press=swap
      list listStyle="grouped" virtualized=true estimated-item-height=180 height=500:
        for s in range(40) key=s:
          section:
            header:
              text `Group ${s}`
            for item in items key=item:
              row testId=`${s}-${item}`:
                text item
            footer:
              text "Two items"
"#,
    );
    let ids = |engine: &mut CoreEngine| ["0-a", "1-a"].map(|id| node_id(engine, id));
    let before = ids(&mut engine);
    assert_ne!(before[0], before[1]);
    let node = node_id(&mut engine, "swap");
    send(&mut engine, &mut scene, Event::Press { node });
    assert_eq!(ids(&mut engine), before);
    for s in 0..2 {
        let y =
            |engine: &mut CoreEngine, item| node_frame(engine, &scene, &format!("{s}-{item}")).1;
        assert!(y(&mut engine, "b") < y(&mut engine, "a"));
    }
}

#[test]
fn section_margins_collapse_across_slots_and_follow_the_first_key() {
    for column in [Column::Ios, Column::Mac, Column::Web] {
        for (style, attrs, labels) in [
            ("grouped", "", false),
            ("grouped", "", true),
            ("plain", "margin-top=36 margin-bottom=12", false),
            (
                "grouped",
                "margin-top=\"40px\" margin-bottom=\"10px\"",
                false,
            ),
            ("inset-grouped", "margin-top=0", false),
            ("inset-grouped", "margin-top=8 margin-bottom=22", false),
        ] {
            let positions = |window: &str| {
                let (head, tail) = if labels {
                    (
                        "header:\n              text \"Heading\"",
                        "footer:\n              text \"Footer\"",
                    )
                } else {
                    ("", "")
                };
                let source = format!(
                    r#"component App:
  state groups = [0, 1, 2]
  action swap:
    groups = [1, 0, 2]
  view:
    column width="100%" height="100%":
      button "Swap" testId="swap" press=swap
      list listStyle="{style}" height=600 {window} testId="days":
        for i in groups key=i:
          section {attrs} testId=`s${{i}}`:
            {head}
            row min-height=250:
              text "A"
            {tail}
"#
                );
                let (mut engine, mut scene) = open_in(column, &source);
                let read = |engine: &mut CoreEngine, scene: &Snapshot| {
                    (
                        frame(engine, scene, "s0"),
                        frame(engine, scene, "s1"),
                        extent(engine, scene),
                    )
                };
                let before = read(&mut engine, &scene);
                let node = node_id(&mut engine, "swap");
                send(&mut engine, &mut scene, Event::Press { node });
                (before, read(&mut engine, &scene))
            };
            let eager = positions("");
            let window = positions("virtualized=true estimated-item-height=220");
            assert_eq!(window, eager, "{column:?} {style} {attrs} labels {labels}");
        }
    }
}

#[test]
fn a_permanent_footer_shares_the_gap_between_windowed_sections() {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path().join("app.contract");
    std::fs::write(
        dir.path().join("app.forma"),
        "forma notes\n\ntheme\n  noteGap = 50px\n",
    )
    .unwrap();
    for (footer, section) in [
        ("margin-bottom=50", ""),
        ("margin-bottom=10", ""),
        ("margin-bottom=50", "margin-bottom=20"),
        ("margin-bottom=10", "margin-bottom=50"),
        (r#"margin-bottom=50 display="none""#, ""),
        (r#"margin-bottom="noteGap""#, ""),
    ] {
        let build = |window: &str| {
            let source = format!(
                r#"component App:
  view:
    list listStyle="inset-grouped" height=230 {window} testId="days":
      for day in range(2) key=day:
        section {section} testId=`day-${{day}}`:
          row min-height=98:
            text "Day"
          footer {footer}:
            text "Note"
"#
            );
            contract::compile_path_source(&path, &source).unwrap()
        };
        let full = build("");
        let window = build("virtualized=true estimated-item-height=120");
        for column in [Column::Ios, Column::Mac, Column::Web] {
            let positions = |plan: &Plan| {
                let (mut engine, scene) = open_plan_in(column, plan);
                (
                    frame(&mut engine, &scene, "day-1"),
                    extent(&mut engine, &scene),
                )
            };
            assert_eq!(
                positions(&window),
                positions(&full),
                "{column:?} footer {footer} {section}"
            );
        }
    }
}

const ROUTED: &str = r#"routes nav:
  home "/"
component App:
  view:
    main viewport-fit="cover" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` position="absolute" inset=0 testId="owner":
          list listStyle="inset-grouped" height=400 testId="days" virtualized=true:
            for i in range(20) key=i:
              section testId=`s${i}`:
                row testId=`row-${i}` min-height=52:
                  text "Mount Fuji"
"#;

#[test]
fn the_controller_can_remove_the_opening_gap_through_a_window_slot() {
    for (style, attrs, gap) in [
        ("inset-grouped", "", 35.),
        ("inset-grouped compact", "", 12.),
        ("grouped compact", "", 12.),
        ("grouped compact", "margin-top=8", 8.),
        ("inset-grouped compact", "margin-block=8", 8.),
    ] {
        for window in ["", "virtualized=true estimated-item-height=90"] {
            let plan = compile(
                &ROUTED
                    .replace("inset-grouped", style)
                    .replace("section testId", &format!("section {attrs} testId"))
                    .replace("virtualized=true", window),
            );
            let (mut engine, mut scene) = open_plan_in(Column::Ios, &plan);
            let owner = mounted(&mut engine, &scene, "owner");
            let report = OwnerSample {
                width: 390.,
                height: 800.,
                cover: 1,
                ..Default::default()
            };
            for top in [35., 0., 4., 12., 42., 35.] {
                let margins = exact_engine_api::ControllerMargins {
                    left: 20.,
                    right: 0.,
                    first_section_top: top,
                };
                let verdict = engine.update_controller_native(
                    owner,
                    report,
                    None,
                    margins,
                    Default::default(),
                    Default::default(),
                );
                assert!(matches!(verdict, Verdict::Accepted | Verdict::Idle));
                sync_snapshot(&mut engine, &mut scene);
                // Grouped cards include a border outside each row.
                let [a, b] = ["row-0", "row-1"].map(|name| {
                    let card = scene.parent(node_id(&mut engine, name)).unwrap();
                    frame_of(&mut engine, &scene, card)
                });
                let opening = if attrs.is_empty() { top } else { gap };
                assert_eq!(
                    (a.1, b.1 - a.1 - a.3),
                    (opening, gap),
                    "{style} {attrs} {window}"
                );
            }
        }
    }
}

#[test]
fn an_empty_compact_list_follows_the_controller_before_its_first_section_mounts() {
    for window in ["", "virtualized=true"] {
        let source = ROUTED
            .replace("inset-grouped", "inset-grouped compact")
            .replace("virtualized=true", window)
            .replace("height=400", "height=10 padding-bottom=0")
            .replace("range(20)", "range(0)");
        let (mut engine, mut scene) = open_in(Column::Ios, &source);
        let owner = mounted(&mut engine, &scene, "owner");
        let list = node_id(&mut engine, "days");
        for (first_section_top, height) in [(0., 10.), (35., 39.)] {
            let report = OwnerSample {
                width: 390.,
                height: 800.,
                cover: 1,
                ..Default::default()
            };
            let margins = exact_engine_api::ControllerMargins {
                first_section_top,
                left: 20.,
                right: 20.,
            };
            let result = engine.update_controller_native(
                owner,
                report,
                None,
                margins,
                Default::default(),
                Default::default(),
            );
            assert!(matches!(result, Verdict::Accepted | Verdict::Idle));
            sync_snapshot(&mut engine, &mut scene);
            assert_eq!(scene.window_frame(list).unwrap().3, height, "{window}");
        }
    }
}
