//! The empty pane of a split on a tab after the first.
use super::*;
use crate::failure_tests::test_host;
use exact_scene::Entry;

fn wide(source: &str) -> Host {
    let mut h = Host::new(&contract::compile(source).unwrap());
    h.engine.open("/library").unwrap();
    h.engine.resize(Viewport {
        width: 1024.,
        height: 768.,
        font: 16.,
    });
    h.apply(&Op::Present);
    h
}

/// The selected tab's entries: its root, then its empty pane while the app shows one.
fn selected(h: &Host) -> Vec<Entry> {
    let entries = h.scene.entries().into_iter().map(|(entry, _)| *entry);
    entries.filter(|entry| entry.stack().is_some()).collect()
}

/// The pane has the order of its tab's root, which is 0 in native builds. Counted from the
/// first tab there, it would be above a visit on its own tab.
#[test]
fn an_empty_pane_keeps_its_place_in_the_stack() {
    let h = wide(
        r#"routes nav:
  tab start "/" Page
  tab home "/library" split Page width=320 empty=Pane:
    item "/library/item" Page
component App:
  view:
    main width="100%" height="100%":
      outlet
component Page:
  view:
    text "Page"
component Pane:
  view:
    text "Empty"
"#,
    );
    let orders: Vec<_> = selected(&h).iter().map(Entry::stack_order).collect();
    let root = u32::from(!cfg!(exact_native));
    assert_eq!(orders, [root, root]);
}

#[test]
fn the_selected_list_owns_its_mounted_placeholder() {
    let source = r#"routes nav:
  tab start "/" split First width=320:
    one "/one" Page
  tab home "/library" split Second width=320:
    item "/library/item" Page
component App:
  view:
    main width="100%" height="100%":
      outlet
component Page:
  view:
    text "Page"
component First:
  view:
    column:
      column navigationSplit="placeholder":
        text "First"
component Second:
  state shown = true
  action turn:
    shown = !shown
  view:
    column position="absolute" inset=0:
      button "Turn" press=turn testId="turn"
      if shown:
        column navigationSplit="placeholder" testId="second":
          text "Second"
"#;
    let single = source.replace(
        "  tab start \"/\" split First width=320:",
        "  tab start \"/\" Page:",
    );
    for app in [source, &single] {
        let mut h = wide(app);
        let list = selected(&h)[0].node;
        for panes in [1, 0, 1] {
            assert_eq!(selected(&h).len(), 1 + panes);
            if panes == 1 {
                assert_eq!(selected(&h)[1].node, h.node("second"));
            }
            assert!(!h.scene.navigation_covered(list), "{panes} panes");
            let whole = h.engine.project_tables().unwrap().unwrap().sides.entries;
            let whole: Vec<_> = whole.values().map(|(entry, _)| *entry).collect();
            let live = h.scene.entries().into_iter().map(|(entry, _)| *entry);
            assert_eq!(whole, live.collect::<Vec<_>>());
            h.apply(&Op::Press("turn"));
            h.apply(&Op::Present);
        }
    }
}

const SIDEBAR: &str = r#"type Page = { visibilityState: string }
type Delivery = { staged: bool }
routes nav:
  home "/" split width=320 minWidth=600:
    detail "/detail"
component App:
  resource page = exactPage() as shape Page
  resource delivery = exactDelivery() as shape Delivery
  state closed = false
  state size = 0
  derive away = page.visibilityState == "hidden" || delivery.staged
  derive pane = closed || away ? "collapsed" : size > 0 ? `${size}` : "none"
  action turn:
    closed = !closed
  action key(k: string):
    closed = k == "b"
  action slide(value: number):
    size = value
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" keydown=key width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}` navigationSplit=pane position="absolute" inset=0:
            text "Library"
        else:
          column navigationKey=`${e.id}` position="absolute" inset=0:
            button "Sidebar" press=turn testId="turn"
            input type="range" min=0 max=2000 value=size input=slide aria-label="Width" testId="size"
"#;

/// `source` at `/detail`, in a window that opens the split.
fn beside(source: &str) -> Host {
    wide_detail(Host::new(&contract::compile(source).unwrap()))
}

fn wide_detail(mut h: Host) -> Host {
    h.engine.open("/detail").unwrap();
    h.engine.resize(Viewport {
        width: 1024.,
        height: 768.,
        font: 16.,
    });
    h.apply(&Op::Present);
    h
}

/// The columns' widths. Each entry stands in a column, and its page has that width.
fn columns(h: &mut Host) -> Vec<u32> {
    h.apply(&Op::Present);
    let columns = h.engine.column_rects();
    let widths: Vec<_> = columns.iter().map(|c| c.width_px).collect();
    let mut used = vec![false; widths.len()];
    for (entry, _) in h.scene.entries() {
        used[entry.column as usize] = true;
        if entry.column == 0 && widths.len() == 1 {
            continue;
        }
        let page = h.scene.item(entry.node).unwrap().node;
        assert_eq!(page.width, widths[entry.column as usize] as f32);
    }
    assert!(used.iter().all(|&used| used), "{widths:?}");
    widths
}

/// The event that a control drawn by a desktop host sends.
fn slide(h: &mut Host, value: f64) {
    let node = h.node("size");
    let value = Some(Value::Number(value));
    h.engine
        .companion_event(node, EventKind::Input, value)
        .unwrap();
}

#[test]
fn a_pane_moves_its_columns_when_its_width_changes_at_one_url() {
    let mut h = beside(SIDEBAR);
    let mut seen = vec![("open", columns(&mut h))];
    for _ in 0..2 {
        h.apply(&Op::Press("turn"));
        seen.push(("press", columns(&mut h)));
    }
    for key in ["b", "a"] {
        let node = h.node("turn");
        let acted = h.engine.dispatch_terminal_key(Some(node), None, key);
        assert_eq!(acted, Ok(true));
        seen.push(("shortcut", columns(&mut h)));
    }
    for value in [280., 400.4, 0.] {
        slide(&mut h, value);
        seen.push(("slider", columns(&mut h)));
    }
    for hidden in [true, false] {
        let changed = h.engine.set_window_visibility(!hidden, hidden);
        assert_eq!(changed, Ok(true));
        seen.push(("window", columns(&mut h)));
    }
    for staged in [true, false] {
        use exact_core_plan::host_facts::HostFacts;
        let update = |facts: &mut HostFacts| facts.delivery.staged = staged;
        assert_eq!(h.engine.update_host_facts(update), Verdict::Accepted);
        seen.push(("fact", columns(&mut h)));
    }
    let (open, closed) = (vec![320, 704], vec![1024]);
    let expected = [
        ("open", open.clone()),
        ("press", closed.clone()),
        ("press", open.clone()),
        ("shortcut", closed.clone()),
        ("shortcut", open.clone()),
        ("slider", vec![280, 744]),
        ("slider", vec![400, 624]),
        ("slider", open.clone()),
        ("window", closed.clone()),
        ("window", open.clone()),
        ("fact", closed),
        ("fact", open),
    ];
    assert_eq!(seen, expected);
    assert_eq!(h.engine.url(), "/detail");
}

#[test]
fn a_pane_that_reads_the_window_moves_its_columns_with_it() {
    let source = SIDEBAR
        .replace("exactPage() as shape Page", "exactViewport() as shape Page")
        .replace("{ visibilityState: string }", "{ height: number }")
        .replace(r#"page.visibilityState == "hidden""#, "page.height < 700");
    let mut h = beside(&source);
    // One width class throughout, by both ways a host reports its size.
    for sample in [false, true] {
        for (height, expected) in [(600., &[1024][..]), (760., &[320, 704])] {
            let mut next = h.engine.viewport_sample();
            next.height = height;
            let verdict = if sample {
                h.engine.resize_with_sample(next)
            } else {
                h.engine.resize(next.viewport())
            };
            assert_eq!(verdict, Verdict::Accepted);
            assert_eq!(columns(&mut h), expected, "{height} {sample}");
        }
    }
    // A resize that moves no column projects no entry.
    let mut next = h.engine.viewport_sample();
    next.height = 740.;
    h.engine.resize_with_sample(next);
    assert!(!h.engine.view.status.routed());
}

const VISITS: &str = r#"routes nav:
  home "/" split width=320 minWidth=600:
    detail "/detail"
component App:
  action follow(url: string):
    nav = push(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" navigationSplit="102" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` navigationSplit=(e.name == "home" && e.id != 0 ? "180" : "none") position="absolute" inset=0:
          if e.name == "home":
            button "Detail" press=follow("/detail") testId=`detail-${e.id}`
          else:
            button "Home" press=follow("/") testId=`home-${e.id}`
"#;

#[test]
fn each_visit_to_a_split_keeps_its_own_width() {
    let mut h = beside(VISITS);
    assert_eq!(
        columns(&mut h),
        [320, 704],
        "the root's own width is no pane's"
    );
    for target in ["home-1", "detail-2"] {
        h.apply(&Op::Press(target));
        h.apply(&Op::Present);
    }
    assert_eq!(columns(&mut h), [320, 180, 524]);
}

/// The web's test of the same name expects these widths too.
#[test]
fn a_split_opens_beside_the_pages_already_in_its_column() {
    let source = VISITS.replace(
        r#"(e.name == "home" && e.id != 0 ? "180" : "none")"#,
        "\"none\"",
    ) + "      column navigationSplit=\"placeholder\":\n        text \"Nothing\"\n";
    for (pane, width, two, three) in [
        (
            "width=320 minPane=200 maxPane=600",
            1024.,
            [320, 704],
            [320, 320, 384],
        ),
        ("width=400", 600., [400, 200], [400, 199, 1]),
    ] {
        let plan = contract::compile(&source.replace("width=320", pane)).unwrap();
        let mut h = Host::new(&plan);
        h.engine.open("/").unwrap();
        h.engine.resize(Viewport {
            width,
            height: 768.,
            font: 16.,
        });
        assert_eq!(columns(&mut h), two);
        h.apply(&Op::Press("detail-0"));
        assert_eq!(columns(&mut h), two);
        for target in ["home-1", "detail-2", "home-3"] {
            h.apply(&Op::Press(target));
            assert_eq!(columns(&mut h), three, "{pane} after {target}");
        }
    }
}

#[test]
fn a_second_list_keeps_its_column_when_the_first_one_hides() {
    let source = VISITS.replace(
        r#"e.name == "home" && e.id != 0 ? "180""#,
        r#"e.id == 0 ? "collapsed""#,
    );
    let mut h = beside(&source);
    for target in ["home-1", "detail-2"] {
        h.apply(&Op::Press(target));
        h.apply(&Op::Present);
    }
    assert_eq!(columns(&mut h), [320, 704]);
}

/// The route's bounds hold for a width that a pane asks for. The divider leaves that width
/// alone, and the width that the person chose returns with "none".
#[test]
fn a_bounded_split_fits_the_width_its_pane_asks_for() {
    let source = SIDEBAR.replace("width=320", "width=320 minPane=200 maxPane=500");
    let mut h = beside(&source);
    assert_eq!(h.engine.set_split_width(1, 360), Verdict::Accepted);
    assert_eq!(columns(&mut h), [360, 664]);
    for (value, width) in [(50., 200), (900., 500), (280., 280)] {
        slide(&mut h, value);
        assert_eq!(columns(&mut h), [width, 1024 - width]);
        assert_eq!(h.engine.set_split_width(1, 340), Verdict::StaleGeneration);
    }
    slide(&mut h, 0.);
    assert_eq!(columns(&mut h), [360, 664]);
}

/// What a pane can ask for, and the columns that follow. Blanks around a number do not count, as
/// on the web, and other text asks for nothing.
const ASKED: [(&str, &[u32]); 4] = [
    ("280", &[280, 744]),
    ("collapsed", &[1024]),
    (" 280 ", &[280, 744]),
    ("inf", &[320, 704]),
];

#[test]
fn a_terminal_that_reports_its_surface_moves_the_columns() {
    let source = SIDEBAR
        .replace("{ staged: bool }", "{ mode: string }")
        .replace("exactDelivery()", "exactSurface(\"terminal\")")
        .replace("  resource page = exactPage() as shape Page\n", "")
        .replace(
            r#"page.visibilityState == "hidden" || delivery.staged"#,
            "false",
        )
        .replace(": \"none\"", ": delivery.mode");
    let plan = contract::compile(&source).unwrap();
    let mut h = Host::new(&plan);
    let inputs = test_host(Viewport {
        width: 320.,
        height: 640.,
        font: 16.,
    });
    let links = exact_core_link::terminal();
    h.engine = CoreEngine::open_terminal(plan, 7, inputs.platform, inputs.viewport, links).unwrap();
    let mut h = wide_detail(h);
    for (mode, expected) in ASKED {
        let sample = crate::TerminalSurfaceSample {
            mode: mode.into(),
            ..Default::default()
        };
        assert_eq!(h.engine.update_terminal_surface(sample), Ok(true));
        assert_eq!(columns(&mut h), expected, "{mode:?}");
    }
}

#[cfg(feature = "app-modules")]
#[test]
fn an_answer_from_a_stream_moves_the_columns() {
    let dir = tempfile::tempdir().unwrap();
    let source = SIDEBAR
        .replace("type Page", "use samples from \"local/meter\"\ntype Page")
        .replace(
            "  state closed",
            "  resource asked = samples() as shape string else empty()\n  state closed",
        )
        .replace(": \"none\"", ": asked");
    for (name, text) in [
        (
            "app.json",
            r#"{"app":{"id":"test.live","name":"Live"},"packages":["local/meter"]}"#,
        ),
        (
            "modules/meter/web/index.mjs",
            "export function samples() {}",
        ),
        (
            "modules/meter/module.contract",
            "module:\n  stream samples: string lossless(10)\n",
        ),
        ("app.contract", &source),
    ] {
        let path = dir.path().join(name);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, text).unwrap();
    }
    let plan = contract::compile_path(&dir.path().join("app.contract")).unwrap();
    let mut h = wide_detail(Host::new(&plan));
    let stream = h.engine.take_calls().remove(0).capability;
    for (sequence, (answer, expected)) in (1..).zip(ASKED) {
        let value = Value::str(answer);
        let verdict = h.engine.publish_module_value(&stream, sequence, value);
        assert_eq!(verdict, Verdict::Accepted);
        assert_eq!(columns(&mut h), expected, "{answer:?}");
    }
}

/// Two visits to one route share the width a person chooses. A visit that asks for a width of
/// its own leaves the divider of the other one alone.
#[test]
fn a_divider_moves_beside_a_visit_that_asks_for_its_width() {
    for (first, second, expected) in [("200", "none", [200, 300]), ("none", "200", [300, 200])] {
        let source = VISITS
            .replace("width=320", "width=320 minPane=100 maxPane=400")
            .replace(
                r#"e.name == "home" && e.id != 0 ? "180" : "none""#,
                &format!(r#"e.id == 0 ? "{first}" : e.name == "home" ? "{second}" : "none""#),
            );
        let mut h = beside(&source);
        for target in ["home-1", "detail-2"] {
            h.apply(&Op::Press(target));
            h.apply(&Op::Present);
        }
        assert_eq!(
            h.engine.set_split_width(1, 300),
            Verdict::Accepted,
            "{first}"
        );
        assert_eq!(columns(&mut h), [expected[0], expected[1], 524]);
    }
}

/// The web's test of the same name expects these widths too.
#[test]
fn two_panes_share_the_room_for_the_widths_they_ask_for() {
    for (asked, split, expected) in [
        ("700", "width=320", [700, 323, 1]),
        ("700", "width=320 minPane=200 maxPane=400", [400, 384, 240]),
        ("none", "width=599", [599, 424, 1]),
    ] {
        let source = VISITS.replace("width=320", split).replace(
            r#"e.name == "home" && e.id != 0 ? "180""#,
            &format!(r#"e.name == "home" ? "{asked}""#),
        );
        let mut h = beside(&source);
        for target in ["home-1", "detail-2"] {
            h.apply(&Op::Press(target));
            h.apply(&Op::Present);
        }
        assert_eq!(columns(&mut h), expected);
    }
}

/// `splitCollapsed` says whether the window has room for the split, not whether the app shows
/// the column.
#[test]
fn a_pane_that_collapses_itself_leaves_split_collapsed_alone() {
    let source = SIDEBAR.replace(
        "button \"Sidebar\"",
        "text (splitCollapsed(nav, \"home\") ? \"narrow\" : \"wide\") testId=\"room\"\n            button \"Sidebar\"",
    );
    let plan = contract::compile(&source).unwrap();
    let inputs = test_host(Viewport {
        width: 320.,
        height: 640.,
        font: 16.,
    });
    let links = exact_core_link::development(&plan, inputs.column, false);
    let mut h = Host::new(&contract::compile(SIDEBAR).unwrap());
    h.engine = CoreEngine::selected(&plan, 7, inputs, links).unwrap();
    let mut h = wide_detail(h);
    let mut seen = Vec::new();
    for (width, press) in [(1024., true), (1024., true), (500., false), (1024., true)] {
        h.engine.resize(Viewport {
            width,
            height: 768.,
            font: 16.,
        });
        if press {
            h.apply(&Op::Press("turn"));
        }
        let columns = columns(&mut h).len();
        let room = h.node("room");
        seen.push((
            columns,
            h.scene.row::<exact_scene::Text>(room).unwrap().1.clone(),
        ));
    }
    let expected = [(1, "wide"), (2, "wide"), (1, "narrow"), (1, "wide")];
    assert_eq!(seen, expected.map(|(n, room)| (n, room.to_owned())));
}

/// An app whose panes only decline the split, or mark its empty side, keeps no requests to
/// compare on each turn.
#[test]
fn only_a_pane_that_asks_for_a_width_has_its_request_kept() {
    let page = r#"(e.name == "home" && e.id != 0 ? "180" : "none")"#;
    for (value, kept) in [
        (r#""none""#, false),
        (r#""280""#, true),
        (r#""collapsed""#, true),
        (page, true),
    ] {
        let source = VISITS
            .replace(r#" navigationSplit="102""#, "")
            .replace(page, value);
        let h = beside(&source);
        let session = h.engine.session.as_ref().unwrap();
        let (routes, _) = session.route().unwrap();
        assert_eq!(
            session.split_panes(routes).requests.is_some(),
            kept,
            "{value}"
        );
    }
}

#[test]
fn a_terminal_that_refreshes_or_reloads_keeps_the_columns_its_pane_asks_for() {
    let source = SIDEBAR
        .replace(
            "component App:",
            "source load() -> Delivery:\n  url \"https://split.example/\"\ncomponent App:",
        )
        .replace(
            "exactDelivery() as shape Delivery",
            "load() as shape Delivery else empty(staged=false)",
        )
        .replace("  resource page = exactPage() as shape Page\n", "")
        .replace(
            r#"page.visibilityState == "hidden" || delivery.staged"#,
            "pending(delivery) && size == 0",
        );
    let plan = contract::compile(&source).unwrap();
    let inputs = test_host(Viewport {
        width: 1024.,
        height: 768.,
        font: 16.,
    });
    let mut h = Host::new(&plan);
    let links = exact_core_link::terminal();
    h.engine = CoreEngine::open_terminal(plan.clone(), 7, inputs.platform, inputs.viewport, links)
        .unwrap();
    let boot = h
        .engine
        .open_terminal_with_surface("/detail", Default::default())
        .unwrap();
    assert!(
        !h.engine.requests_changed(),
        "the entries follow the first request"
    );
    assert_eq!(columns(&mut h), [1024]);
    let work = h.engine.take_work().remove(0);
    let reply = exact_engine_api::Reply::Response {
        status: 200,
        headers: Vec::new(),
        body: r#"{"staged":false}"#.into(),
    };
    h.engine.deliver(&work.capability, reply);
    assert_eq!(columns(&mut h), [320, 704]);

    assert_eq!(h.engine.refresh_terminal_sources(&["load"]), Ok(true));
    assert!(h.engine.view.status.routed());
    assert_eq!(columns(&mut h), [1024]);
    slide(&mut h, 280.);
    assert_eq!(columns(&mut h), [280, 744]);

    let (engine, ..) = h
        .engine
        .reload_terminal_plan(plan, 8, &boot, Default::default())
        .unwrap();
    let mut reloaded = Host {
        engine,
        scene: Default::default(),
        last: None,
    };
    assert!(
        !reloaded.engine.requests_changed(),
        "the entries follow the carried request"
    );
    assert_eq!(columns(&mut reloaded), [280, 744]);
}
