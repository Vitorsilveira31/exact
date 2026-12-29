use super::*;
use exact_core_plan::{native_tables::NativeTables, StyleColumn};

fn desktop() -> Links {
    Links {
        native: Some(&NativeTables::GTK),
        ..exact_core_link::dynamic_images(StyleColumn::Neutral)
    }
}

fn open_display(plan: exact_plan::Plan, links: Links, width: f32, height: f32) -> CoreEngine {
    let mut engine = CoreEngine::product(
        plan,
        1,
        HostInputs {
            viewport: Viewport {
                width,
                height,
                font: 16.,
            },
            platform: Box::new(Cell),
            column: links.style_column.unwrap(),
        },
        links,
    )
    .unwrap();
    engine.open("/").unwrap();
    engine
}

#[test]
fn desktop_text_wrap_balances_only_headings_that_request_it() {
    for (style, balance) in [("pretty", false), ("auto", false), ("balance", true)] {
        let source = format!(
            r#"component App:
  view:
    text "Heading" text-wrap="{style}"
"#
        );
        let mut engine = open_display(contract::compile(&source).unwrap(), desktop(), 360., 200.);
        let (_, display) = engine.take_revision_with_display(None).unwrap().unwrap();
        let paragraph = display
            .nodes
            .values()
            .find_map(|node| node.paragraph.as_ref())
            .unwrap();
        assert_eq!(paragraph.balance, balance, "{style}");
    }
}

#[test]
fn only_an_app_that_declares_motion_has_its_nodes_read_for_it() {
    for (style, reads) in [
        ("opacity=0.5", false),
        ("scale=2", true),
        ("translate=\"4px 50%\"", true),
        ("transition=\"opacity 1s\"", true),
    ] {
        let source = format!("component App:\n  view:\n    column {style}:\n      text \"Card\"\n");
        let plan = contract::compile(&source).unwrap();
        let mut engine = open_display(plan, desktop(), 360., 200.);
        let (_, display) = engine.take_revision_with_display(None).unwrap().unwrap();
        let moving = display.nodes.values().filter(|m| m.motion.is_some());
        let found = (engine.view.moves, moving.count());
        assert_eq!(found, (reads, usize::from(reads)), "{style}");
    }
}

#[test]
fn a_transform_on_a_shape_alone_reads_no_node_for_motion() {
    let shape = "svg width=20 height=20 viewBox=\"0 0 20 20\":\n      rect width=8 height=8 transform=\"skewX(5)\"";
    let boxed = "column transform=\"skewX(5deg)\":\n      text \"Card\"";
    for (view, reads) in [(shape, false), (boxed, true)] {
        let source = format!("component App:\n  view:\n    {view}\n");
        let plan = contract::compile(&source).unwrap();
        let links = Links {
            native: Some(&NativeTables::GTK),
            ..exact_core_link::dynamic_window(StyleColumn::Neutral, true)
        };
        let engine = open_display(plan, links, 360., 200.);
        assert!(engine.admitted.used().contains_key("style.transform"));
        assert_eq!(engine.view.moves, reads, "{view}");
    }
}

#[test]
fn both_displays_publish_busy_state_tab_order_and_menu_action_independently() {
    let plan = contract::compile(
        r#"component App:
  state mode = ""
  action change(k: string):
    mode = k
  view:
    column(keydown=change, aria-busy=(mode == "b"), testId="owner", aria-live="polite", tabindex=(mode == "t" ? 0 : -1)):
      button popovertarget="options" popovertargetaction=(mode == "c" ? "hide" : "toggle"):
        text("Options")
      column id="options" popover="auto":
        text("Waiting")
"#,
    )
    .unwrap();
    let terminal = exact_core_link::terminal();
    for (links, sparse) in [(terminal, true), (terminal, false), (desktop(), true)] {
        let mut engine = open_display(plan.clone(), links, 300., 120.);
        let mut previous = None;
        for key in ["", "b", "r", "t", "r", "c", "r"] {
            if previous.is_some() {
                assert!(engine.dispatch_terminal_key(None, None, key).unwrap());
            }
            let (rev, next) = if sparse {
                engine.take_revision_with_display(previous.as_ref())
            } else {
                engine.take_revision_with_terminal(previous.as_ref())
            }
            .unwrap()
            .unwrap_or_else(|| panic!("key {key:?} failed to publish"));
            assert_eq!(rev.header.revision, next.revision);
            let owner = next
                .nodes
                .values()
                .find(|m| m.test_id.as_deref() == Some("owner"))
                .unwrap();
            assert_eq!(owner.aria_busy, key == "b");
            assert_eq!(owner.live.as_deref(), Some("polite"));
            assert_eq!(owner.negative_tab_index(), key != "t");
            let opener = next
                .nodes
                .values()
                .filter_map(|m| m.popover.as_deref())
                .find(|p| p.target.as_deref() == Some("options"))
                .unwrap();
            assert_eq!(opener.hide, key == "c");
            let h = rev.header;
            assert_eq!(
                engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
                Verdict::Accepted
            );
            previous = Some(next);
        }
    }
}

#[test]
fn a_bound_type_takes_the_limit_away_and_gives_it_back() {
    let plan = contract::compile(
        r#"component App:
  state mode = ""
  action change(k: string):
    mode = k
  view:
    column(keydown=change, aria-label="Form", tabindex=0):
      input type=(mode == "n" ? "number" : "text") maxlength=12 aria-label="Code" testId="code"
"#,
    )
    .unwrap();
    let mut engine = open_display(plan, desktop(), 300., 120.);
    let mut previous = None;
    for (key, limit) in [("", Some(12)), ("n", None), ("t", Some(12))] {
        if previous.is_some() {
            assert!(engine.dispatch_terminal_key(None, None, key).unwrap());
        }
        let (rev, next) = engine
            .take_revision_with_display(previous.as_ref())
            .unwrap()
            .unwrap_or_else(|| panic!("key {key:?} failed to publish"));
        let code = next
            .nodes
            .values()
            .find(|m| m.test_id.as_deref() == Some("code"));
        let prefs = code.unwrap().preferences.as_deref();
        assert_eq!(prefs.and_then(|p| p.max_length), limit, "key {key:?}");
        let h = rev.header;
        assert_eq!(
            engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
            Verdict::Accepted
        );
        previous = Some(next);
    }
}

#[test]
fn a_placeholder_colour_survives_with_or_without_authored_preferences() {
    let plan = contract::compile(
        r##"component App:
  view:
    column:
      input placeholder="Hint" aria-label="Name" testId="bare"
      input placeholder="Hint" aria-label="City" testId="tint":
        ::placeholder:
          color="#ff000080"
      input placeholder="Hint" aria-label="Email" testId="both" inputmode="email" maxlength=12:
        ::placeholder:
          color="#ff000080"
      input type="number" maxlength=12 aria-label="Count" testId="number"
"##,
    )
    .unwrap();
    let mut engine = open_display(
        plan,
        exact_core_link::dynamic_images(StyleColumn::Neutral),
        300.,
        120.,
    );
    let (_, shown) = engine.take_revision_with_display(None).unwrap().unwrap();
    let prefs = |id| {
        shown
            .nodes
            .values()
            .find(|m| m.test_id.as_deref() == Some(id))
            .unwrap()
            .preferences
            .as_deref()
    };
    assert_eq!(prefs("bare"), None);
    let tint = prefs("tint").unwrap();
    assert_eq!(tint.placeholder_colour.unwrap()[0], 0xff000080);
    let both = prefs("both").unwrap();
    assert_eq!(both.placeholder_colour, tint.placeholder_colour);
    assert_eq!(both.input_mode.as_deref(), Some("email"));
    assert_eq!(both.max_length, Some(12));
    assert_eq!(prefs("number").and_then(|p| p.max_length), None);
}

#[cfg(target_os = "linux")]
#[test]
fn a_new_window_reads_each_repeated_declaration_once() {
    let plan = contract::compile(
        r#"component App:
  view:
    list(virtualized=true, estimated-item-height=48, width=320, height=144):
      for i in range(200) key=i:
        button(height=48, testId=`accept-${i}`):
          text(`Accept ${i}`)
"#,
    )
    .unwrap();
    let mut engine = open_display(plan, exact_core_link::terminal(), 320., 144.);
    let (rev, first) = engine.take_revision_with_display(None).unwrap().unwrap();
    assert_eq!(engine.view.sites.repeated_reads.get(), 2);
    let list = engine
        .view
        .last
        .as_ref()
        .unwrap()
        .tables
        .items
        .iter()
        .find(|item| item.node.flags & exact_scene::flag::SCROLLS != 0)
        .unwrap()
        .node
        .node;
    let h = rev.header;
    assert_eq!(
        engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
        Verdict::Accepted
    );
    assert_eq!(
        engine.post(Event::Scroll {
            node: list,
            motion: exact_engine_api::ScrollMotion::Offset(4800.),
            position: None
        }),
        Verdict::Queued
    );
    let _ = engine.run();
    let (_, next) = engine
        .take_revision_with_display(Some(&first))
        .unwrap()
        .unwrap();
    let has = |c: &TerminalCompanion, id: &str| {
        c.nodes.values().any(|m| m.test_id.as_deref() == Some(id))
    };
    assert!(has(&first, "accept-0") && !has(&next, "accept-0"));
    assert!(has(&next, "accept-100") && !has(&first, "accept-100"));
    #[cfg(debug_assertions)]
    {
        let core = engine.session.as_ref().unwrap().core();
        let before = core.counters().reader_row_reads;
        let replay = engine.extract_terminal_companion::<true>(next.revision);
        let reads = core.counters().reader_row_reads - before;
        assert_eq!(replay, next);
        let items = engine.view.last.as_ref().unwrap().tables.items.len();
        assert!(
            (next.nodes.len()..=items).contains(&(reads as usize)),
            "{reads} reads for {items} items"
        );
    }
    assert_eq!(engine.view.sites.repeated_reads.get(), 2);
}

#[test]
fn list_controls_keep_their_own_menu_target() {
    let terminal = exact_core_link::terminal();
    for (links, attrs) in [
        (terminal, r#"popover="auto""#),
        (terminal, r#"popover="manual", role="menu""#),
        (desktop(), r#"popover="auto", role="menu""#),
    ] {
        let plan = contract::compile(&format!(
            r#"component App:
  view:
    column:
      for i in range(2) key=i:
        button(testId=`open-${{i}}`, popovertarget=`menu-${{i}}`, popovertargetaction="hide"):
          text(`Open ${{i}}`)
        column(id=`menu-${{i}}`, {attrs}, testId=`panel-${{i}}`):
          text("Menu")
        button(testId=`plain-${{i}}`):
          text("Other")
"#
        ))
        .unwrap();
        let mut engine = open_display(plan, links, 300., 240.);
        let (_, display) = engine.take_revision_with_display(None).unwrap().unwrap();
        let menu = |name: String| {
            display
                .nodes
                .values()
                .find(|m| m.test_id.as_ref() == Some(&name))
                .unwrap()
                .popover
                .as_deref()
        };
        for i in 0..2 {
            let action = menu(format!("open-{i}")).unwrap();
            assert!(action.hide);
            assert_eq!(action.target.as_ref(), Some(&format!("menu-{i}")));
            assert!(menu(format!("panel-{i}")).is_some());
            assert!(menu(format!("plain-{i}")).is_none());
        }
    }
}

#[cfg(feature = "desktop-audio")]
#[test]
fn seeded_a_hidden_audio_element_delivers_pause_and_replacement() {
    let plan = contract::compile(
        r#"component App:
  state paused = true
  state source = "first"
  state level = 2
  state rate = 1
  state confirmed = 0
  state muted = false
  state result = "waiting"
  action key(name: string):
    if name == "r":
      rate = 1.5
    if name == "s":
      rate = 0.1
    if name == "f":
      rate = 10
    if name == "v":
      level = 0.25
    if name == "m":
      muted = !muted
    if name == "t":
      paused = !paused
    if name == "n":
      source = "next"
  action heard(speed: number):
    confirmed = speed
  action finish:
    result = "ended"
    paused = true
  action failed(reason: string):
    result = reason
    paused = true
  view:
    column keydown=key:
      audio source paused=paused playbackRate=rate ratechange=heard volume=level muted=muted ended=finish error=failed testId="track"
      text "Player"
"#,
    )
    .unwrap();
    let links = Links {
        native: Some(
            &const {
                NativeTables::DESKTOP_AUDIO
                    .with_media_volume(true)
                    .with_media_rate(true)
            },
        ),
        ..exact_core_link::dynamic(StyleColumn::Neutral)
    };
    let mut engine: CoreEngine = CoreEngine::open_terminal(
        plan,
        1,
        Box::new(Cell),
        Viewport {
            width: 320.,
            height: 240.,
            font: 16.,
        },
        links,
    )
    .unwrap();
    engine.open("/").unwrap();
    let mut previous = None;
    let mut update = |engine: &mut CoreEngine, volume: f64, rate: f64| {
        let (rev, next) = engine
            .take_revision_with_display(previous.as_ref())
            .unwrap()
            .expect("a hidden audio change must reach the presenter");
        assert_eq!(
            engine.acknowledge(Acknowledgement {
                session: rev.header.session,
                generation: rev.header.generation,
                revision: rev.header.revision,
            }),
            Verdict::Accepted
        );
        assert_eq!(next.audio.len(), 1);
        let track = next.audio.values().next().unwrap().clone();
        assert_eq!(next.audio_volume[&track.node], volume);
        assert_eq!(next.audio_rate[&track.node], rate);
        previous = Some(next);
        track
    };
    let first = update(&mut engine, 1., 1.);
    assert!(first.paused);
    assert_eq!(first.source, "first");
    assert!(engine.dispatch_terminal_key(None, None, "t").unwrap());
    let playing = update(&mut engine, 1., 1.);
    assert!(!playing.paused);
    for (key, rate) in [("s", 0.25), ("f", 4.), ("r", 1.5)] {
        assert!(engine.dispatch_terminal_key(None, None, key).unwrap());
        assert_eq!(update(&mut engine, 1., rate), playing);
        engine
            .audio_event(&playing, AudioEvent::RateChanged(rate))
            .unwrap();
        assert_eq!(engine.slot_by_name("confirmed"), Some(&Value::Number(rate)));
    }
    for (key, level) in [("v", 0.25), ("m", 0.), ("m", 0.25)] {
        assert!(engine.dispatch_terminal_key(None, None, key).unwrap());
        assert_eq!(update(&mut engine, level, 1.5), playing);
    }
    assert!(engine.dispatch_terminal_key(None, None, "n").unwrap());
    let next = update(&mut engine, 0.25, 1.5);
    assert_eq!(next.source, "next");
    engine.audio_event(&playing, AudioEvent::Ended).unwrap();
    let mut retired = next.clone();
    retired.generation += 1;
    engine.audio_event(&retired, AudioEvent::Error).unwrap();
    assert_eq!(
        engine.slot_by_name("result").and_then(|v| v.as_str()),
        Some("waiting")
    );
    engine.audio_event(&next, AudioEvent::Ended).unwrap();
    assert_eq!(
        engine.slot_by_name("result").and_then(|v| v.as_str()),
        Some("ended")
    );
    assert!(update(&mut engine, 0.25, 1.5).paused);
    engine.audio_event(&next, AudioEvent::Error).unwrap();
    assert_eq!(
        engine.slot_by_name("result").and_then(|v| v.as_str()),
        Some("error")
    );
}

#[test]
fn a_field_s_text_is_cut_to_its_maxlength_between_characters() {
    let fit = |limit, kept, text| fit_field(Some(limit), kept, text);
    assert_eq!(fit_field(None, ["", ""], "a🙂"), "a🙂");
    assert_eq!(fit(5, ["ab", ""], "c🙂"), "c🙂");
    assert_eq!(fit(4, ["ab", ""], "c🙂d"), "c", "an emoji needs two units");
    assert_eq!(fit(4, ["🙂", "b"], "éx"), "é");
    assert_eq!(fit(0, ["", ""], "a"), "");
    assert_eq!(fit(2, ["long", ""], "a"), "", "a longer text has no room");
}

#[cfg(not(exact_no_scene_colours))]
#[test]
fn a_press_scales_the_owner_by_a_factor_and_sets_the_childs_scale() {
    let plan = contract::compile(
        r#"component App:
  state n = 0
  action go:
    n = n + 1
  view:
    column:
      button testId="base" aria-label="Dot" press=go appearance="none" scale=1.2:
        :active:
          scale=1.08
          #dot:
            scale=1
        view#dot testId="dot" width=10 height=10 scale=0
      button testId="noop" press=go appearance="none" -exact-press-opacity=1:
        :active:
          scale=1
        text "No change"
      button testId="reset" press=go appearance="none":
        :hover:
          scale=1.2
        :active:
          scale=1
        text "Reset"
"#,
    )
    .unwrap();
    let mut engine = open_display(plan, desktop(), 360., 200.);
    let (_, display) = engine.take_revision_with_display(None).unwrap().unwrap();
    let press = |id| {
        let node = display
            .nodes
            .values()
            .find(|m| m.test_id.as_deref() == Some(id))
            .unwrap();
        node.held.as_ref().map(|h| h.press)
    };
    let base = press("base").unwrap();
    let dot = press("dot").unwrap();
    assert_eq!(press("reset").unwrap().scale_x, 1.);
    assert!(press("noop").is_none());
    assert_eq!([base.scale_x, base.scale_y], [1.08; 2]);
    assert_eq!((dot.up, dot.scale_x, dot.scale_y), (1, 1., 1.));
}

fn windows_engine(source: &str) -> CoreEngine {
    let links = exact_core_link::dynamic(StyleColumn::Neutral).with_windows_events();
    let mut engine = open_display(contract::compile(source).unwrap(), links, 320., 240.);
    let h = engine.take_revision().unwrap().unwrap().header;
    assert_eq!(
        engine.acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
        Verdict::Accepted
    );
    engine
}

fn press(engine: &mut CoreEngine, id: &str) -> Verdict {
    let Ok(Answered::Node(Some(node))) = engine.sync(Question::Find { test_id: id.into() }) else {
        panic!("missing {id}");
    };
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    engine.run()
}

#[test]
fn windows_presses_keep_prevention_within_one_event() {
    let mut engine = windows_engine(
        r#"component App:
  state seen = false
  action cancel:
    preventDefault()
  action next(e: MouseEvent):
    if !e.defaultPrevented:
      seen = true
  view:
    column:
      button "Cancel" press=cancel testId="cancel"
      button "Next" press=next testId="next"
      if seen:
        text "New press" testId="seen"
"#,
    );
    assert_eq!(press(&mut engine, "cancel"), Verdict::Accepted);
    assert_eq!(press(&mut engine, "next"), Verdict::Accepted);
    assert!(engine.test_target("seen").is_some());
    assert!(engine.drain_terminal_commands().is_empty());
}

#[test]
fn windows_presses_bubble_before_link_navigation() {
    let mut engine = windows_engine(
        r#"routes nav:
  home "/"
  item "/item"
component App:
  state calls = 0
  action parent:
    if calls == 0:
      preventDefault()
    calls = calls + 1
  view:
    column:
      button press=parent aria-label="Parent":
        link "Next" href="/item" testId="next"
      if calls == 2:
        text "Twice" testId="twice"
      link "Empty" href="" testId="empty"
"#,
    );
    assert_eq!(press(&mut engine, "empty"), Verdict::Dropped);
    assert_eq!(press(&mut engine, "next"), Verdict::Accepted);
    assert_eq!(engine.url(), "/");
    assert_eq!(press(&mut engine, "next"), Verdict::Accepted);
    assert_eq!(engine.url(), "/item");
    assert!(engine.test_target("twice").is_some());
}

#[test]
fn windows_presses_keep_dialog_commands_without_a_display() {
    let mut engine = windows_engine(
        r#"component App:
  view:
    column:
      button "Open" commandfor="ask" command="show-modal" testId="open"
      dialog id="ask" aria-label="Ask":
        button "Done" commandfor="ask" command="close" testId="done"
"#,
    );
    assert_eq!(press(&mut engine, "open"), Verdict::Accepted);
    assert_eq!(engine.open_modals(), ["ask"]);
    assert_eq!(press(&mut engine, "done"), Verdict::Accepted);
    assert!(engine.open_modals().is_empty());
}
