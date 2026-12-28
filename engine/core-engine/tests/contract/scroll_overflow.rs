use super::{host, received, sample, Engine, Event, Snapshot, Text, Verdict, VIEWPORT};

#[cfg(all(exact_native, not(exact_host_appkit)))]
#[test]
fn uikit_scroll_positions_carry_the_requested_axes_and_behavior() {
    for (behavior, base) in [("auto", 0), ("smooth", 3)] {
        let source = format!(
            r#"component App:
  state offset = 0
  action next:
    offset = 60
  view:
    column:
      scroll scrollLeft=offset scroll-behavior="{behavior}" height=40:
        view width=400
      scroll scrollTop=offset scroll-behavior="{behavior}" height=40:
        view height=160
      scroll scrollLeft=offset scrollTop=offset scroll-behavior="{behavior}" height=40:
        view width=400 height=160
      button "Next" press=next
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut inputs = host(VIEWPORT);
        inputs.column = exact_core_plan::StyleColumn::Ios;
        let mut links = exact_core_link::dynamic(inputs.column);
        links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
        let mut engine = exact_core_engine::CoreEngine::selected(&plan, 1, inputs, links).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        for offset in [0., 60.] {
            super::present(&mut engine, &mut scene);
            let children = &scene.item(scene.tables().roots[0]).unwrap().children;
            for (i, left, top) in [(0, offset, 0.), (1, 0., offset), (2, offset, offset)] {
                let (row, _) = scene
                    .row::<exact_scene::ScrollPosition>(children[i])
                    .unwrap();
                assert_eq!(
                    (row.axes, row.left, row.top),
                    (base + i as u32 + 1, left, top)
                );
            }
            if offset == 0. {
                assert_eq!(
                    engine.post(Event::Press { node: children[3] }),
                    Verdict::Queued
                );
                assert_eq!(engine.run(), Verdict::Accepted);
            }
        }
    }
}

#[test]
fn zero_list_padding_preserves_row_width_and_scroll_extent_in_a_flex_row() {
    use exact_engine_api::{Cause, ScrollMotion};
    let plan = contract::compile(
        r#"component App:
  state padded = false
  action toggle:
    padded = !padded
  view:
    row:
      list listStyle="none" width=120 height=48 box-sizing="border-box" padding-left=(padded ? "4px" : "0%") padding-right=(padded ? "8px" : "0%") overflow-y="auto":
        for i in range(4) key=i:
          view height=24
      button "Toggle" press=toggle
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut check = |engine: &mut exact_core_engine::CoreEngine, x, width| {
        let ack = received(engine, &mut scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
        let root = scene.item(scene.tables().roots[0]).unwrap();
        let list = scene.item(root.children[0]).unwrap();
        let toggle = scene.item(root.children[1]).unwrap();
        assert_eq!((list.node.width, toggle.node.x), (120., 120.));
        assert_eq!(list.children.len(), 4);
        for &id in list.children.iter() {
            let row = &scene.item(id).unwrap().node;
            assert_eq!((row.x, row.width), (x, width));
        }
        let end = Event::Scroll {
            node: list.node.node,
            motion: ScrollMotion::End,
            position: None,
        };
        assert_eq!(engine.post(end), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        let Cause::Event(Event::Scroll {
            position: Some(pos),
            ..
        }) = engine.turns(0).last().unwrap().cause
        else {
            panic!("missing scroll position");
        };
        assert_eq!((pos.offset, pos.maximum), (48., 48.));
        toggle.node.node
    };
    check(&mut engine, 0., 120.);
    assert_eq!(engine.resize(sample(237.)), Verdict::Accepted);
    let node = check(&mut engine, 0., 120.);
    for (x, width) in [(4., 108.), (0., 120.)] {
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        check(&mut engine, x, width);
    }
}

#[test]
fn bound_scroll_overflow_keeps_the_clip_and_horizontal_position() {
    for port in [r#"list listStyle="none""#, "scroll"] {
        for terminal in [false, true] {
            check_scroll_row(port, "", 140., terminal);
            check_scroll_row(
                port,
                "\n        view width=20 height=20 flex-shrink=0",
                160.,
                terminal,
            );
        }
    }
}

#[test]
fn bound_scroll_overflow_refuses_extents_missing_from_child_frames() {
    for extra in [" margin-right=20", ":\n        view width=300 height=10"] {
        let plan = contract::compile(&format!(
            r#"component App:
  state automatic = true
  view:
    scroll display="flex" flex-direction="row" width=100 height=40 overflow-x=(automatic ? "auto" : "scroll") overflow-y="hidden":
      view width=240 height=20 flex-shrink=0{extra}
"#
        ))
        .unwrap();
        for terminal in [false, true] {
            let error = open_row(&plan, terminal).err();
            assert!(
                error
                    .as_deref()
                    .is_some_and(|e| e.contains("style-binding.computed")),
                "{extra} {terminal} {error:?}"
            );
        }
    }
}

fn open_row(
    plan: &exact_plan::Plan,
    terminal: bool,
) -> Result<exact_core_engine::CoreEngine, String> {
    if terminal {
        exact_core_engine::CoreEngine::open_terminal(
            plan.clone(),
            1,
            host(VIEWPORT).platform,
            VIEWPORT,
            exact_core_link::terminal(),
        )
    } else {
        exact_core_engine::CoreEngine::new(plan, 1, host(VIEWPORT))
    }
}

fn check_scroll_row(port: &str, extra: &str, maximum: f64, terminal: bool) {
    use exact_engine_api::{Cause, ScrollMotion};
    let plan = contract::compile(&format!(
        r#"component App:
  state automatic = true
  state report = ""
  action moved(x: number, y: number, event: ScrollEvent):
    report = `${{x}}:${{y}}:${{event.scrollLeft}}:${{event.scrollWidth}}:${{event.clientWidth}}`
  action toggle:
    automatic = !automatic
  view:
    column:
      {port} display="flex" flex-direction="row" width=100 height=40 flex-shrink=0 class=(automatic ? A : B) scroll=moved:
        view width=240 height=20 flex-shrink=0{extra}
      button "Toggle" press=toggle
      text (automatic ? "Auto" : "Scroll")
      text report

style A:
  overflow-x="auto"
  overflow-y="hidden"

style B:
  overflow-x="scroll"
  overflow-y="hidden"
"#
    ))
    .unwrap();
    let mut engine = open_row(&plan, terminal).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut toggle = None;
    for (label, motion, offset) in [
        ("Auto", ScrollMotion::End, maximum),
        ("Scroll", ScrollMotion::By(-25.), maximum - 25.),
        ("Auto", ScrollMotion::By(10.), maximum - 15.),
    ] {
        if let Some(node) = toggle {
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
        }
        let ack = received(&mut engine, &mut scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
        let root = scene.item(scene.tables().roots[0]).unwrap();
        let port = root.children[0];
        let report = root.children[3];
        toggle = Some(root.children[1]);
        assert_eq!(scene.row::<Text>(root.children[2]).unwrap().1, label);
        let list = scene.item(port).unwrap();
        assert_ne!(list.node.flags & exact_scene::flag::SCROLLS, 0);
        let clip = scene.row::<exact_scene::ClipRect>(port).unwrap().0;
        assert_eq!(
            (clip.x, clip.y, clip.width, clip.height),
            (0., 0., 100., 40.)
        );
        let child = &scene.item(list.children[0]).unwrap().node;
        assert_eq!((child.width, child.height), (240., 20.));
        let last = &scene.item(*list.children.last().unwrap()).unwrap().node;
        assert_eq!(f64::from(last.x + last.width - list.node.width), maximum);
        let scroll = Event::Scroll {
            node: port,
            motion,
            position: None,
        };
        assert_eq!(engine.post(scroll), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        let Cause::Event(Event::Scroll {
            position: Some(pos),
            ..
        }) = engine.turns(0).last().unwrap().cause
        else {
            panic!("missing scroll position");
        };
        assert_eq!((pos.offset, pos.maximum), (offset, maximum), "{extra}");
        let ack = received(&mut engine, &mut scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
        assert_eq!(
            scene.row::<Text>(report).unwrap().1,
            format!("{offset}:0:{offset}:{}:100", maximum + 100.)
        );
    }
}

#[test]
fn bound_scroll_overflow_refuses_a_second_scroll_axis_and_cell_insets() {
    let normal = r#"component App:
  state automatic = true
  view:
    list listStyle="none" height=120:
      scroll display="flex" flex-direction="row" width=100 height=40 flex-shrink=0 overflow-x=(automatic ? "auto" : "scroll") overflow-y="hidden":
        view width=240 height=20 flex-shrink=0
"#;
    let open = |source: &str| {
        let plan = contract::compile(source).unwrap();
        let mut inputs = host(VIEWPORT);
        inputs.column = exact_kernel_style::style::metrics::Column::Ios;
        exact_core_engine::CoreEngine::new(&plan, 1, inputs)
    };
    open(normal).unwrap().open("/").unwrap();
    for invalid in [
        normal.replace("height=20", "height=80"),
        normal.replace("height=20", "height=(automatic ? 20 : 80)"),
        normal.replace(r#"listStyle="none""#, ""),
    ] {
        let error = open(&invalid).err();
        assert!(
            error
                .as_deref()
                .is_some_and(|e| e.contains("style-binding.computed")),
            "{invalid}: {error:?}"
        );
    }
}

#[test]
fn reverse_flex_needs_a_forward_scroll_container() {
    for direction in [r#""column-reverse""#, r#"(back ? "row-reverse" : "row")"#] {
        let plan = contract::compile(&format!(
            r#"component App:
  state back = false
  view:
    scroll display="flex" flex-direction={direction} width=80 height=80:
      view width=160 height=160 flex-shrink=0
"#
        ))
        .unwrap();
        let error = open_row(&plan, false).err();
        assert!(
            error
                .as_deref()
                .is_some_and(|e| e.contains("layout.reverse-scroll")),
            "{error:?}"
        );
    }
}

#[test]
fn a_reversed_scroll_update_refuses_the_turn_by_name() {
    let plan = contract::compile(
        r#"component App:
  state axis = "column"
  action toggle:
    axis = `${axis}-reverse`
  view:
    column:
      scroll display="flex" flex-direction=axis width=80 height=80 testId="port":
        row flex-direction="row-reverse" height=160 flex-shrink=0:
          view width=10 height=10
      button "Toggle" press=toggle
"#,
    )
    .unwrap();
    let mut engine = open_row(&plan, false).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let ack = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    let node = scene.item(scene.tables().roots[0]).unwrap().children[1];
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::CommitRefused);
    let turn = engine.next_turn_index() - 1;
    assert_eq!(engine.refusal(turn), Some("layout.reverse-scroll"));
    assert_eq!(
        engine.turn_error(Verdict::CommitRefused),
        "turn CommitRefused. Action `toggle` refused because of layout.reverse-scroll on testId \
         \"port\": put the reversed row or column inside the scroll container"
    );
}

#[test]
fn either_class_can_reverse_the_scroll_port() {
    for port in ["scroll", r#"list listStyle="none""#] {
        for choice in ["back ? A : B", "back ? B : A"] {
            let plan = contract::compile(&format!(
                r#"component App:
  state back = false
  view:
    {port} display="flex" width=80 height=80 class=({choice}):
      view width=160 height=160 flex-shrink=0

style A:
  gap=2

style B:
  flex-direction="row-reverse"
"#
            ))
            .unwrap();
            let error = open_row(&plan, false).err();
            assert!(
                error
                    .as_deref()
                    .is_some_and(|e| e.contains("layout.reverse-scroll")),
                "{port} {choice} {error:?}"
            );
        }
    }
}

/// A chart of months over a grid, in one scroller that opens at the newest week.
#[cfg(all(exact_native, not(exact_host_appkit)))]
#[test]
fn a_sideways_scroll_opens_at_its_trailing_edge_once() {
    for direction in ["ltr", "rtl"] {
        opens_at_its_trailing_edge(direction);
    }
}

#[cfg(all(exact_native, not(exact_host_appkit)))]
fn opens_at_its_trailing_edge(direction: &str) {
    let source = r#"component App:
  state wide = 100
  state count = 4
  action load:
    wide = 600
  action more:
    count = count + 1
  action grow:
    wide = 660
  action fit:
    wide = 100
  view:
    column width=200:
      scroll overflow-x="scroll" overflow-y="hidden" scroll-start="end" height=80 direction="ltr":
        view width=wide height=80:
          text `${count}`
      button "Load" press=load
      button "More" press=more
      button "Grow" press=grow
      button "Fit" press=fit
"#
    .replace("ltr", direction);
    let plan = contract::compile(&source).unwrap();
    let mut inputs = host(VIEWPORT);
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut links = exact_core_link::dynamic(inputs.column);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = exact_core_engine::CoreEngine::selected(&plan, 1, inputs, links).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    super::present(&mut engine, &mut scene);
    let children = scene
        .item(scene.tables().roots[0])
        .unwrap()
        .children
        .clone();
    let request = |scene: &Snapshot| {
        scene
            .row::<exact_scene::ScrollPosition>(children[0])
            .map(|(row, _)| (row.axes, row.left, row.top))
    };
    // Nothing overflows yet, so there is no end to open at.
    assert_eq!(request(&scene), None);
    // A chart that fits again gives up its end, and opens there once more when it outgrows the box.
    for button in [1, 2, 3, 4, 1] {
        assert_eq!(
            engine.post(Event::Press {
                node: children[button]
            }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), Verdict::Accepted);
        super::present(&mut engine, &mut scene);
        // The hosts write a request only when it differs from the last one. Positions count down
        // from 0 where the content continues to the left.
        let far = if direction == "rtl" {
            f32::MIN
        } else {
            f32::MAX
        };
        let end = (button != 4).then_some((1, far, 0.));
        assert_eq!(request(&scene), end, "{direction} {button}");
    }
}

/// A host scrolls from the left edge of the content. The engine moves content that continues to the
/// left into reach, and counts from the right edge, where such content starts.
#[test]
fn a_right_to_left_rail_starts_at_its_right_edge() {
    use exact_engine_api::{Cause, ScrollMotion};
    use exact_scene::{flag, ScrollExtent};
    let plan = contract::compile(
        r#"component App:
  state count = 3
  state seen = "none"
  action more:
    count = count + 1
  action fewer:
    count = 1
  action scrolled(x: number, y: number):
    seen = `${x}`
  view:
    column width=200:
      scroll direction="rtl" display="flex" flex-direction="row" overflow-x="scroll" overflow-y="hidden" height=40 scroll=scrolled scroll-snap-type="x mandatory":
        for i in range(count) key=i:
          view width=100 height=40 flex-shrink=0 background-color="gray" scroll-snap-align="start":
            view width=10 height=10 background-color="red"
      text seen
      button "More" press=more
      button "Fewer" press=fewer
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    super::present(&mut engine, &mut scene);
    let root = scene.tables().roots[0];
    let [rail, seen, more, fewer] = scene.item(root).unwrap().children[..] else {
        panic!("four children");
    };
    // Each card's left edge, the marker inside the first card, the width of the content, and
    // whether a host starts at the right.
    let shown = |scene: &Snapshot| {
        let item = scene.item(rail).unwrap();
        let cards = item.children.iter().map(|&card| scene.item(card).unwrap());
        let marker = scene.item(cards.clone().next().unwrap().children[0]);
        let extent = scene.row::<ScrollExtent>(rail);
        (
            cards.map(|card| card.node.x).collect::<Vec<_>>(),
            marker.unwrap().node.x,
            extent.map_or(0., |(extent, _)| extent.width),
            item.node.flags & flag::LAYOUTRTL != 0,
        )
    };
    let turn = |engine: &mut exact_core_engine::CoreEngine, scene: &mut Snapshot, event| {
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        super::present(engine, scene);
    };
    assert_eq!(shown(&scene), (vec![200., 100., 0.], 90., 300., true));
    // A card's start is its right edge, which a host calls its end.
    #[cfg(exact_native)]
    {
        let card = scene.item(rail).unwrap().children[0];
        let (area, _) = scene.row::<exact_scene::SnapArea>(card).unwrap();
        assert_eq!((area.x_align, area.x), (2, 200.));
    }
    for (motion, offset, left) in [
        (ScrollMotion::End, 0., "-100"),
        (ScrollMotion::By(30.), 30., "-70"),
        (ScrollMotion::Offset(80.), 80., "-20"),
        (ScrollMotion::Start, 100., "0"),
        (ScrollMotion::Offset(60.), 60., "-40"),
    ] {
        let event = Event::Scroll {
            node: rail,
            motion,
            position: None,
        };
        turn(&mut engine, &mut scene, event);
        let Cause::Event(Event::Scroll {
            position: Some(at), ..
        }) = engine.turns(0).last().unwrap().cause
        else {
            panic!("missing scroll position");
        };
        assert_eq!((at.offset, at.maximum), (offset, 100.), "{motion:?}");
        assert_eq!(scene.row::<Text>(seen).unwrap().1, left, "{motion:?}");
    }
    // A new card moves the ones before it, which the turn did not lay out again.
    turn(&mut engine, &mut scene, Event::Press { node: more });
    let four = (vec![300., 200., 100., 0.], 90., 400., true);
    assert_eq!(shown(&scene), four);
    // The reader stays 40 from the start: a step continues from there.
    let step = Event::Scroll {
        node: rail,
        motion: ScrollMotion::By(-10.),
        position: None,
    };
    turn(&mut engine, &mut scene, step);
    assert_eq!(scene.row::<Text>(seen).unwrap().1, "-50");
    // One card fits, at the right edge.
    turn(&mut engine, &mut scene, Event::Press { node: fewer });
    assert_eq!(shown(&scene), (vec![100.], 90., 0., false));
}

#[test]
fn wide_content_of_a_right_to_left_page_shows_its_start() {
    use exact_scene::flag;
    let plan = contract::compile(
        r#"component App:
  view:
    column direction="rtl" width=200:
      scroll overflow-x="hidden" overflow-y="auto" height=40:
        view width=300 height=80 background-color="gray"
      scroll overflow-x="auto" overflow-y="auto" height=40:
        view width=300 height=80 background-color="gray"
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    super::present(&mut engine, &mut scene);
    let tables = scene.tables();
    let mut pages = tables.items.iter().map(|item| item.node.node);
    // Hidden content stays out of view at the left. A page that also scrolls sideways reaches it.
    for (x, left) in [(-100., false), (0., true)] {
        let scrolls = |id: &u32| scene.item(*id).unwrap().node.flags & flag::SCROLLS != 0;
        let page = scene.item(pages.find(scrolls).unwrap()).unwrap();
        assert_eq!(scene.item(page.children[0]).unwrap().node.x, x);
        assert_eq!(page.node.flags & flag::LAYOUTRTL != 0, left);
    }
}

/// A native build leaves a box with `overflow: auto` a view when it is reversed or paints a gradient,
/// and a button always. No host scrolls these.
#[test]
fn a_right_to_left_box_that_stays_a_view_shows_its_start() {
    let cards = r#"
      for i in range(3) key=i:
        view width=100 height=40 flex-shrink=0 background-color="gray""#;
    let label = r#"
      text "abcdefgh" flex-shrink=0"#;
    let row = |tag, flow, width, content| {
        let style = r#"direction="rtl" display="flex" overflow-x="auto" height=40"#;
        format!(
            "component App:\n  view:\n    {tag} {style} flex-direction=\"{flow}\" width={width}:{content}\n"
        )
    };
    for (source, expected) in [
        (row("view", "row", 200, cards), &[100., 0., -100.][..]),
        (row("view", "row-reverse", 200, cards), &[0., 100., 200.]),
        (
            row("button padding=0 border-width=0", "row", 20, label),
            &[-44.],
        ),
    ] {
        let plan = contract::compile(&source).unwrap();
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        super::present(&mut engine, &mut scene);
        let children = &scene.item(scene.tables().roots[0]).unwrap().children;
        let left = |&child| scene.item(child).unwrap().node.x;
        let found: Vec<_> = children.iter().map(left).collect();
        assert_eq!(found, expected, "{source}");
    }
}

#[test]
fn a_resize_that_reverses_a_scroll_container_is_refused_by_its_key() {
    let plan = contract::compile(
        r#"type Viewport = { width: number }
component App:
  resource window = exactViewport() as shape Viewport
  view:
    column:
      scroll display="flex" flex-direction=`column${window.width < 200 ? "-reverse" : ""}` height=80:
        view height=160 flex-shrink=0
"#,
    )
    .unwrap();
    let narrow = super::Viewport {
        width: 100.,
        ..VIEWPORT
    };
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(narrow)).unwrap();
    let refusal = engine.open("/").unwrap_err();
    assert_eq!(refusal.detail, "layout.reverse-scroll");
    assert!(
        refusal.fix.starts_with("put the reversed row"),
        "{}",
        refusal.fix
    );
    let mut engine = open_row(&plan, false).unwrap();
    engine.open("/").unwrap();
    assert_eq!(engine.resize(narrow), Verdict::CommitRefused);
    let refusal = engine.resize_refusal().unwrap();
    assert_eq!(refusal.detail, "layout.reverse-scroll");
    assert_eq!(engine.resize(VIEWPORT), Verdict::Accepted);
}

#[test]
fn a_clip_margin_widens_the_paint_beside_the_scroll_axis_and_moves_nothing() {
    let open = |margin: &str| {
        let source = format!(
            r#"component App:
  view:
    column:
      scroll overflow-x="scroll" overflow-y="hidden" height=120 {margin}:
        view width=600 height=120
      scroll overflow-x="hidden" overflow-y="scroll" height=120 {margin}:
        view width=100 height=600
      text "Below"
"#
        );
        let plan = contract::compile(&source).unwrap();
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        super::present(&mut engine, &mut scene);
        scene
    };
    let plain = open("");
    let wide = open("-exact-scroll-clip-margin=8");
    let children = |scene: &Snapshot| {
        let root = scene.item(scene.tables().roots[0]).unwrap();
        root.children.to_vec()
    };
    let (before, after) = (children(&plain), children(&wide));
    for (i, past) in [Some((0., 8.)), Some((8., 0.)), None]
        .into_iter()
        .enumerate()
    {
        let row = wide.row::<exact_scene::ScrollClip>(after[i]);
        assert_eq!(row.map(|(r, _)| (r.x, r.y)), past);
        assert!(plain.row::<exact_scene::ScrollClip>(before[i]).is_none());
        let frame = |scene: &Snapshot, id| {
            let node = scene.item(id).unwrap().node;
            let clip = scene.row::<exact_scene::ClipRect>(id);
            (
                [node.x, node.y, node.width, node.height],
                clip.map(|(c, _)| [c.x, c.y, c.width, c.height]),
            )
        };
        assert_eq!(frame(&plain, before[i]), frame(&wide, after[i]));
    }
    let zero = open("-exact-scroll-clip-margin=0");
    assert!(zero
        .row::<exact_scene::ScrollClip>(children(&zero)[0])
        .is_none());
}

#[test]
fn a_rounded_parent_still_clips_its_last_departing_child() {
    use super::{find, present};
    use exact_scene::ClipRect;
    let plan = contract::compile(
        r##"keyframes leave:
  from translate="0 0"
  to translate="100px 0"
component App:
  state shown = true
  action drop:
    shown = false
  view:
    column:
      button "Drop" testId="drop" press=drop
      scroll testId="empty" height=40 width=80
      box testId="alone" width=80 height=40 overflow="hidden" border-radius=12:
        if shown:
          box width=60 height=30 background-color="#ff0000" -exact-exit-animation="leave 1s linear both"
      box testId="pair" width=80 height=40 overflow="hidden" border-radius=12:
        if shown:
          box width=60 height=30 background-color="#ff0000" -exact-exit-animation="leave 1s linear both"
        box width=10 height=10
"##,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let empty = find(&mut engine, "empty").unwrap();
    assert!(scene.row::<ClipRect>(empty).is_none());
    let parents = ["pair", "alone"].map(|name| find(&mut engine, name).unwrap());
    let drop = find(&mut engine, "drop").unwrap();
    for remaining in [1, 0] {
        if remaining == 0 {
            assert_eq!(engine.post(Event::Press { node: drop }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            present(&mut engine, &mut scene);
        }
        for (parent, extra) in parents.into_iter().zip([1, 0]) {
            assert_eq!(
                scene.item(parent).unwrap().children.len(),
                remaining + extra
            );
            let clip = scene
                .row::<ClipRect>(parent)
                .map(|(c, _)| (c.width, c.height));
            assert_eq!(
                clip,
                Some((80., 40.)),
                "{remaining} departing, {extra} siblings"
            );
        }
    }
}
