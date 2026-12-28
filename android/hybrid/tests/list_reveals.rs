use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

#[cfg(any(exact_list_reveals, exact_field_commands))]
mod wire;

#[cfg(any(exact_android_canvas, not(exact_list_reveals)))]
const NESTED: &str =
    include_str!("../../../engine/core-engine/tests/fixtures/nested-reveal.contract");
const CHAPTERS: &str = r#"component App:
  state selected = "none"
  action jump:
    selected = "five"
    scrollIntoView("chapters", "five", behavior="smooth")
  action instant:
    scrollIntoView("chapters", "four", block="start", behavior="instant")
  action restore:
    scrollIntoView("chapters", "four", offset=-7)
  action missing:
    scrollIntoView("chapters", "absent")
  view:
    column width=320 height="100%":
      button "Jump" press=jump testId="jump"
      button "Instant" press=instant testId="instant"
      button "Restore" press=restore testId="restore"
      button "Missing" press=missing testId="missing"
      text selected testId="target"
      list id="chapters" virtualized=true estimated-item-height=250 listStyle="none" height=350 testId="chapters":
        for chapter in ["one", "two", "three", "four", "five", "six"] key=chapter:
          column height=250:
            text chapter testId=chapter
"#;

#[cfg(all(exact_native, exact_android_canvas))]
#[test]
fn android_selects_the_presenters_its_actions_use() {
    let browse = r#"component App:
  view:
    column:
      input id="query" aria-label="Search"
      text "scrollIntoView"
      list virtualized=true estimated-item-height=250 height=350:
        for i in range(6) key=i:
          text i.toString()
"#;
    for (app, reveals, fields) in [
        (NESTED, true, false),
        (CHAPTERS, true, false),
        (SEARCH, false, true),
        (browse, false, false),
    ] {
        let plan = contract::compile(app).unwrap();
        assert_eq!(exact_core_link::plan_uses_element_scroll(&plan), reveals);
        assert_eq!(exact_core_link::plan_uses_field_commands(&plan), fields);
        let source = exact_core_link::emit(&plan).unwrap();
        let mask: u32 = source
            .lines()
            .find_map(|line| {
                line.trim()
                    .strip_prefix("property_mask: ")?
                    .strip_suffix(',')?
                    .parse()
                    .ok()
            })
            .unwrap();
        assert_eq!(
            mask & exact_core_plan::HOST_COMMANDS != 0,
            reveals || fields
        );
    }
    let answered = SEARCH.replace(
        r#"setSelectionRange("query", 2, 5)"#,
        r#"setSelectionRange("query", 2, 5, then=moved)"#,
    );
    let answered = answered.replace(
        "  action select:",
        "  action moved(outcome: string, start: number, end: number):\n    query = outcome\n  action select:",
    );
    let error = exact_core_link::emit(&contract::compile(&answered).unwrap()).unwrap_err();
    assert!(error.contains("setSelectionRange.then"), "{error}");
}

fn boot_app(source: &str) -> Result<Session, String> {
    boot_plan(&contract::compile(source).unwrap())
}

fn boot_plan(plan: &exact_plan::Plan) -> Result<Session, String> {
    Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
}

#[cfg(exact_list_reveals)]
fn mount(source: &str) -> (Session, wire::Mirror) {
    let mut session = boot_app(source).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    (session, scene)
}

#[cfg(all(exact_android_canvas, exact_list_reveals))]
#[test]
fn a_press_reveals_an_offscreen_element_in_a_plain_scroll() {
    let (mut session, mut scene) = mount(NESTED);
    let port = scene.by_test_id("across").unwrap();
    let target = scene.by_test_id("leaf").unwrap();
    assert!(!scene.nodes[&port].windowed);
    let [left, _, width, _] = scene.absolute(port);
    assert!(scene.absolute(target)[0] >= left + width);

    press(&mut session, &scene, "jump");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(
        scene.reveals,
        [
            [target, 0, 0, 10 * 64, 0, 0],
            [port, 0, 0, 5 * 64, 0, 0],
            [target, 1, 1, 2, 0, 0]
        ]
    );
    assert!(session.take_delta().is_none());
}

#[cfg(all(exact_android_canvas, exact_list_reveals))]
#[test]
fn a_press_moves_a_named_scroller_and_the_page_in_front() {
    let app = |document: &str| {
        format!(
            r#"component App:
  action named:
    scrollBy("inner", 16, -200.5)
  action page:
    scrollBy(0, 200)
  view:
    column width=320 height=300:
      button "Named" press=named testId="named"
      button "Page" press=page testId="page"
      scroll {document} id="outer" testId="outer" height=100:
        scroll id="inner" testId="inner" height=50 flex-shrink=0:
          column height=400
        column height=900 flex-shrink=0
"#
        )
    };
    let (mut session, mut scene) = mount(&app("document"));
    let [outer, inner] = ["outer", "inner"].map(|id| scene.by_test_id(id).unwrap());
    let mut act = |name: &str| {
        press(&mut session, &scene, name);
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        std::mem::take(&mut scene.reveals)
    };
    let bits = f32::to_bits;
    assert_eq!(act("named"), [[inner, 17, bits(16.), bits(-200.5), 0, 0]]);
    assert_eq!(act("page"), [[outer, 17, 0, bits(200.), 0, 0]]);

    // In a loop, `document` can depend on the row.
    let looped = r#"component App:
  action page:
    scrollBy(0, 200)
  view:
    column width=320 height=300:
      button "Page" press=page testId="page"
      for n in [1, 2] key=n:
        scroll document=(n == 1) testId=`outer-${n}` height=100:
          column height=900
"#;
    let (mut session, mut scene) = mount(looped);
    let first = scene.by_test_id("outer-1").unwrap();
    press(&mut session, &scene, "page");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(scene.reveals, [[first, 17, 0, bits(200.), 0, 0]]);

    // A page without a document scroller moves nothing.
    let (mut session, scene) = mount(&app(""));
    press(&mut session, &scene, "page");
    assert!(session.take_delta().is_none());
}

/// The host writes its development log to stderr off device, so the press runs in a process of
/// its own.
#[cfg(all(exact_android_canvas, exact_list_reveals, exact_android_diagnostics))]
#[test]
fn a_page_without_a_document_scroller_is_named_in_the_log() {
    let test = "a_press_moves_a_named_scroller_and_the_page_in_front";
    let output = std::process::Command::new(std::env::current_exe().unwrap())
        .args(["--exact", test, "--nocapture"])
        .output()
        .unwrap();
    let log = String::from_utf8(output.stderr).unwrap();
    assert!(output.status.success(), "{log}");
    let named = log.matches(exact_core_engine::NO_DOCUMENT_SCROLLER);
    assert_eq!(named.count(), 1, "{log}");
}

#[cfg(all(exact_android_canvas, exact_list_reveals, exact_scroll_metrics))]
#[test]
fn scroll_metrics_equal_the_record_of_the_last_scroll_event() {
    let numbers = |m: &str| {
        format!("${{{m}.scrollLeft}},${{{m}.scrollTop}} ${{{m}.scrollWidth}}x${{{m}.scrollHeight}} ${{{m}.clientWidth}}x${{{m}.clientHeight}}")
    };
    let source = format!(
        r#"component App:
  state rows = 1
  state heard = ""
  state seen = ""
  action moved(x: number, y: number, e: ScrollEvent):
    heard = `{}`
  action grow:
    rows = 2
  action look:
    seen = (match scrollMetrics("feed") {{ case some(m) => `{}`, case none => "none" }})
  view:
    column width=320 height=300:
      button "Grow" press=grow testId="grow"
      button "Look" press=look testId="look"
      text heard testId="heard"
      text seen testId="seen"
      scroll id="feed" scroll=moved testId="feed" height=100:
        for i in range(rows) key=i:
          column height=500 flex-shrink=0
"#,
        numbers("e"),
        numbers("m"),
    );
    let (mut session, mut scene) = mount(&source);
    let feed = scene.by_test_id("feed").unwrap();
    let settle = |session: &mut Session, scene: &mut wire::Mirror| {
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
    };
    let text = |scene: &wire::Mirror, id: &str| {
        let node = scene.by_test_id(id).unwrap();
        scene.nodes[&node].text.clone()
    };
    press(&mut session, &scene, "look");
    settle(&mut session, &mut scene);
    assert_eq!(text(&scene, "seen"), "0,0 320x500 320x100");
    press(&mut session, &scene, "grow");
    settle(&mut session, &mut scene);
    press(&mut session, &scene, "look");
    settle(&mut session, &mut scene);
    assert_eq!(text(&scene, "seen"), "0,0 320x1000 320x100");
    assert!(session.scroll(feed, 120., 2));
    settle(&mut session, &mut scene);
    assert_eq!(text(&scene, "heard"), "0,120 320x1000 320x100");
    press(&mut session, &scene, "look");
    settle(&mut session, &mut scene);
    assert_eq!(text(&scene, "seen"), text(&scene, "heard"));
}

#[cfg(all(exact_android_canvas, exact_list_reveals, exact_point_reads))]
#[test]
fn an_action_finds_what_shows_under_a_point() {
    let (mut session, mut scene) = mount(
        r#"component App:
  state seen = ""
  action look(id: string, x: number, y: number):
    let at = frame(id)
    let one = (match elementFromPoint(at.x + x, at.y + y) { case some(id) => id, case none => "none" })
    seen = `${one}: ${elementsFromPoint(at.x + x, at.y + y).join(" ")}`
  action ask:
    showModal("ask")
  view:
    column width=320 height=600:
      view position="relative" height=40 id="pile":
        view id="high" z-index=2 position="absolute" top=0 left=0 width=50 height=40
        view id="low" position="absolute" top=0 left=0 width=50 height=40
        view id="glass" pointer-events="none" z-index=3 position="absolute" top=0 left=0 width=50 height=40
      scroll id="feed" testId="feed" height=100:
        column id="first" height=80 flex-shrink=0
        column id="second" height=500 flex-shrink=0
      scroll id="rail" testId="rail" overflow-x="auto" overflow-y="auto" height=20:
        row width=1000 height=20 flex-shrink=0:
          column id="left" width=200 height=20 flex-shrink=0
          column id="right" width=800 height=20 flex-shrink=0
      button "Pile" press=look("pile", 5, 5) testId="pile"
      button "Feed" press=look("feed", 5, 5) testId="top"
      button "Rail" press=look("rail", 5, 5) testId="along"
      button "Past" press=look("feed", 60, -5) testId="past"
      button "Ask" press=ask testId="ask"
      text seen testId="seen"
      dialog id="ask" aria-label="Ask" width=200 height=100:
        button "Behind" press=look("pile", 5, 5) testId="behind"
"#,
    );
    let [feed, rail] = ["feed", "rail"].map(|name| scene.by_test_id(name).unwrap());
    assert!(scene.nodes[&rail].reports_scroll_x && !scene.nodes[&feed].reports_scroll_x);
    let mut look = |session: &mut Session, name: &str| {
        // A dialog is not reachable from the page.
        let id = scene.any_by_test_id(name)[0];
        assert!(
            session.press(scene.revision, id, scene.nodes[&id].generation, 1),
            "{name}"
        );
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        scene.nodes[&scene.by_test_id("seen").unwrap()].text.clone()
    };
    assert_eq!(look(&mut session, "pile"), "high: high low pile");
    assert_eq!(look(&mut session, "past"), "pile: pile");
    assert_eq!(look(&mut session, "top"), "first: first feed");
    // Kotlin reports a scroller that nothing hears only outside its quiet interval.
    let scrollers = [feed, rail].map(|id| session.quiet_interval(id));
    assert_eq!(scrollers, [None; 2]);
    assert!(session.scroll(feed, 120., 2));
    assert_eq!(look(&mut session, "top"), "second: second feed");
    assert!(session.scroll(rail, 300., 3));
    assert_eq!(look(&mut session, "along"), "right: right rail");
    look(&mut session, "ask");
    assert_eq!(look(&mut session, "behind"), "ask: ask");
}

#[cfg(not(exact_list_reveals))]
#[test]
fn an_unlinked_host_refuses_both_reveals_before_first_paint() {
    for source in [NESTED, CHAPTERS] {
        let message = boot_app(source).err().expect("unlinked reveal");
        assert!(message.contains("exact_list_reveals"), "{message}");
    }
}

#[cfg(any(exact_list_reveals, exact_field_commands))]
fn refuse_delivery(session: &mut Session) {
    let exact_android::flight::FlightState::InFlight {
        flight_seq,
        revision,
        generation,
        ..
    } = session.flight_state()
    else {
        panic!("missing flight")
    };
    assert!(!session.acknowledge_delta(flight_seq + 1, revision, generation));
    assert!(!session.refuse_delta(flight_seq + 1, revision, generation));
    assert!(session.refuse_delta(flight_seq, revision, generation));
}

#[cfg(any(exact_list_reveals, exact_field_commands))]
fn press(session: &mut Session, scene: &wire::Mirror, name: &str) {
    let id = scene.by_test_id(name).unwrap();
    assert!(session.press(scene.revision, id, scene.nodes[&id].generation, 1));
}

#[cfg(exact_list_reveals)]
#[test]
fn each_reveal_names_a_row_in_its_own_frame_even_without_a_scene_change() {
    let (mut session, mut scene) = mount(CHAPTERS);
    assert!(scene.reveals.is_empty());
    let list = scene.by_test_id("chapters").unwrap();
    for (action, key, top, mode) in [
        ("jump", "five", 1000., [1, 0, 3, 1, 0]),
        ("instant", "four", 750., [1, 0, 3, 0, 0]),
        ("restore", "four", 750., [2, (-7f32).to_bits(), 0, 0, 0]),
    ] {
        press(&mut session, &scene, action);
        let frame = scene.apply(
            session
                .take_delta()
                .expect("a reveal must reach the canvas"),
        );
        assert!(session.take_delta().is_none());
        let [[row, rest @ ..]] = scene.reveals.as_slice() else {
            panic!("expected one reveal, got {:?}", scene.reveals);
        };
        assert_eq!(*rest, mode);
        assert!(scene.texts_under(*row).iter().any(|text| text == key));
        assert_eq!(scene.absolute(*row)[1] - scene.absolute(list)[1], top);
        if action == "restore" {
            assert_eq!(frame.encoded, 0, "a mounted row needs only the command");
        }
        assert!(session.acknowledge_in_flight());
        assert!(session.take_delta().is_none());
    }
    press(&mut session, &scene, "missing");
    assert!(session.take_delta().is_none());
    assert!(session.set_dark(true));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(
        scene.reveals.is_empty(),
        "a theme refresh cannot replay a seek"
    );
}

#[cfg(all(exact_android_canvas, exact_list_reveals))]
#[test]
fn the_canvas_receives_scroll_padding_only_for_aligned_reveals() {
    let source = CHAPTERS.replace("height=350", "height=350 scroll-padding-top=8");
    let plan = contract::compile(&source).unwrap();
    #[cfg(exact_native)]
    exact_core_link::emit(&plan).unwrap();
    let mut session = boot_plan(&plan).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let list = scene.by_test_id("chapters").unwrap();
    assert!(scene.nodes[&list].windowed);
    press(&mut session, &scene, "instant");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let &[insets, [row, 1, 0, 3, 0, 0]] = scene.reveals.as_slice() else {
        panic!("expected padding before the reveal: {:?}", scene.reveals);
    };
    assert_eq!(insets, [list, 0, 8 * 64, 0, 0, 0]);
    press(&mut session, &scene, "restore");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(scene.reveals, [[row, 2, (-7f32).to_bits(), 0, 0, 0]]);
}

#[cfg(exact_list_reveals)]
#[test]
fn the_first_scroll_report_keeps_the_revealed_chapter_at_the_start() {
    for (estimate, chapter) in [
        (144, "five"),
        (120, "three"),
        (120, "five"),
        (120, "nine"),
        (20, "five"),
    ] {
        let source = format!(
            r#"component App:
  state seen = "ready"
  action report(x: number, y: number):
    seen = y.toString()
  action jump:
    scrollIntoView("chapters", "{chapter}", block="start", behavior="smooth")
  view:
    column width=320 height=640:
      button "Jump" press=jump testId="jump"
      text seen testId="seen"
      list id="chapters" virtualized=true initial-item-count=5 estimated-item-height={estimate} scroll=report listStyle="none" height=240 testId="chapters":
        for chapter in ["one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve"] key=chapter:
          column height=120 padding=12:
            text chapter testId=chapter
"#
        );
        let (mut session, mut scene) = mount(&source);
        // Placement measures two 240-point viewports before the first frame.
        // Without it the list opens with the five authored rows.
        let mounted = if cfg!(exact_android_placement) {
            chapter == "three"
        } else {
            chapter != "nine"
        };
        assert_eq!(scene.by_test_id(chapter).is_some(), mounted);
        let list = scene.by_test_id("chapters").unwrap();
        press(&mut session, &scene, "jump");
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let [[row, 1, 0, 3, 1, 0]] = scene.reveals.as_slice() else {
            panic!("expected a smooth reveal at the start");
        };
        assert!(scene.texts_under(*row).iter().any(|text| text == chapter));
        let top = scene.absolute(*row)[1] - scene.absolute(list)[1];
        let label = |scene: &wire::Mirror| {
            scene.absolute(scene.by_test_id(chapter).unwrap())[1] - scene.absolute(list)[1]
        };
        assert_eq!(label(&scene), top + 12.);
        assert!(session.scroll(list, f64::from(top), 2));
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        assert_eq!(label(&scene), top + 12., "estimate {estimate}");
        assert_eq!(
            scene.nodes[&scene.by_test_id("seen").unwrap()].text,
            top.to_string()
        );
    }
}

#[cfg(exact_list_reveals)]
#[test]
fn a_refused_mounted_row_command_is_not_replayed_on_recovery() {
    let (mut session, mut scene) = mount(CHAPTERS);
    press(&mut session, &scene, "instant");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    press(&mut session, &scene, "restore");
    scene.apply(session.take_delta().unwrap());
    refuse_delivery(&mut session);
    let frame = scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(frame.whole && scene.reveals.is_empty());
}

const SEARCH: &str = r#"component App:
  state query = ""
  state presses = 0
  action edit(value: string):
    query = value
  action search:
    presses = presses + 1
    focus("query")
  action reset:
    blur()
    blur("missing")
    blur("query")
    focus("query")
  action select:
    focus("query")
    setSelectionRange("query", 2, 5)
    setSelectionRange("query", 9, 4)
    setSelectionRange("query", 1, 3, "backward")
    setSelectionRange("query", -1, 99999999999)
    setSelectionRange("missing", 0, 1)
  view:
    column:
      button "Select" press=select testId="select"
      button "Search" press=search testId="search"
      button "Reset" press=reset testId="reset"
      input id="query" testId="field" value=query input=edit aria-label="Search" height=48
      text presses.toString() testId="count"
"#;

#[test]
fn a_valid_focus_cannot_mask_an_invalid_command_in_the_same_action() {
    let valid = r#"focus("query")"#;
    for command in [
        "focus()",
        r#"blur("query", true)"#,
        r#"focus("query", true)"#,
    ] {
        let source = SEARCH.replacen(valid, &format!("{command}\n    {valid}"), 1);
        let plan = contract::compile(&source).unwrap();
        let check = |error: String| assert!(error.contains("blur()"), "{command}: {error}");
        check(boot_plan(&plan).err().expect("invalid field command"));
        #[cfg(all(exact_native, exact_android_canvas))]
        check(exact_core_link::emit(&plan).unwrap_err());
    }
}

#[cfg(not(exact_field_commands))]
#[test]
fn an_unlinked_host_refuses_field_commands() {
    let error = boot_app(SEARCH).err().expect("no field presenter");
    assert!(error.contains("exact_field_commands"), "{error}");
}

#[cfg(exact_field_commands)]
#[test]
fn field_commands_deliver_only_live_editors_in_order() {
    #[cfg(all(exact_native, exact_android_canvas))]
    exact_core_link::emit(&contract::compile(SEARCH).unwrap()).unwrap();
    let mut session = boot_app(SEARCH).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let editor = scene.by_test_id("field").unwrap();
    let focus = [editor, 3, 0, 0, 0, 0];
    press(&mut session, &scene, "search");
    scene.apply(session.take_delta().unwrap());
    assert_eq!(scene.nodes[&scene.by_test_id("count").unwrap()].text, "1");
    assert_eq!(scene.reveals, [focus]);
    assert!(session.take_delta().is_none());
    assert!(session.acknowledge_in_flight());
    assert!(session.take_delta().is_none());

    press(&mut session, &scene, "reset");
    let frame = scene.apply(session.take_delta().unwrap());
    assert_eq!(frame.encoded, 0);
    assert_eq!(
        scene.reveals,
        [[0, 4, 0, 0, 0, 0], [editor, 4, 0, 0, 0, 0], focus]
    );
    refuse_delivery(&mut session);
    let frame = scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(frame.whole && scene.reveals.is_empty());

    press(&mut session, &scene, "select");
    scene.apply(session.take_delta().unwrap());
    let range = |anchor, edge| [editor, 5, anchor, edge, 0, 0];
    assert_eq!(
        scene.reveals,
        [
            focus,
            range(2, 5),
            range(4, 4),
            range(3, 1),
            range(0, i32::MAX as u32)
        ]
    );
}

#[cfg(exact_field_commands)]
#[test]
fn selecting_text_names_the_editor_that_a_press_mounts_or_finds() {
    let plan = contract::compile(
        r#"component App:
  state editing = false
  action rename:
    editing = true
    selectText("name")
  view:
    column:
      button "Rename" press=rename testId="rename"
      if editing:
        input id="name" value="Draft" aria-label="Name" testId="field"
"#,
    )
    .unwrap();
    #[cfg(all(exact_native, exact_android_canvas))]
    exact_core_link::emit(&plan).unwrap();
    let mut session = boot_plan(&plan).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    press(&mut session, &scene, "rename");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let editor = scene.by_test_id("field").unwrap();
    assert_eq!(scene.reveals, [[editor, 6, 0, i32::MAX as u32, 0, 0]]);
    // The second press changes no state, so the command comes without a change of the scene.
    press(&mut session, &scene, "rename");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(scene.reveals, [[editor, 6, 0, i32::MAX as u32, 0, 0]]);
}

#[cfg(all(exact_list_reveals, exact_field_commands))]
#[test]
fn the_new_editor_and_keyed_reveal_share_one_ordered_frame() {
    let mut session = boot_app(
        r#"component App:
  state editing = false
  action jump:
    editing = true
    blur()
    scrollIntoView("chapters", "five", behavior="smooth")
    focus("query")
  view:
    column width=320 height="100%":
      button "Jump" press=jump testId="jump"
      if editing:
        input id="query" aria-label="Search" testId="field" height=48
      list id="chapters" virtualized=true estimated-item-height=250 listStyle="none" height=350:
        for chapter in ["one", "two", "three", "four", "five", "six"] key=chapter:
          column height=250:
            text chapter testId=chapter
"#,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(scene.by_test_id("field").is_none());
    press(&mut session, &scene, "jump");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let editor = scene.by_test_id("field").unwrap();
    let [blur, reveal, focus] = scene.reveals.as_slice() else {
        panic!("lost command order: {:?}", scene.reveals)
    };
    assert_eq!(*blur, [0, 4, 0, 0, 0, 0]);
    assert_eq!(reveal[1..], [1, 0, 3, 1, 0]);
    assert!(scene
        .texts_under(reveal[0])
        .iter()
        .any(|text| text == "five"));
    assert_eq!(*focus, [editor, 3, 0, 0, 0, 0]);
    assert!(session.take_delta().is_none());
}

#[cfg(all(exact_native, exact_dialogs, exact_field_commands))]
const EDITOR: &str = r#"component App:
  state edits = 0
  action edit:
    edits = edits + 1
    showModal("editor")
    focus("query")
  action done:
    close("editor")
    focus("search")
  view:
    column:
      input id="search" aria-label="Search" testId="search" height=48
      button "Edit" press=edit testId="edit"
      text edits.toString() testId="edits"
      dialog id="editor" closedby="any" testId="editor":
        column:
          input id="title" aria-label="Title" testId="title" height=48
          input id="query" aria-label="Query" testId="query" height=48
          button "Done" press=done testId="done"
"#;

/// Apply and acknowledge every frame. Return each focus command with the dialog on top of
/// the host's stack when it arrived: the host takes that dialog's fields, or the page's.
#[cfg(all(exact_native, exact_dialogs, exact_field_commands))]
fn focus_surfaces(session: &mut Session, scene: &mut wire::Mirror) -> Vec<(u32, Option<u32>)> {
    let mut out = Vec::new();
    for _ in 0..8 {
        let Some(delta) = session.take_delta() else {
            return out;
        };
        scene.apply(delta);
        let top = scene
            .dialogs
            .as_ref()
            .and_then(|t| t.open_stack.last().copied());
        out.extend(
            scene
                .reveals
                .iter()
                .filter(|r| r[1] == 3)
                .map(|r| (r[0], top)),
        );
        assert!(session.acknowledge_in_flight());
    }
    panic!("the session kept publishing");
}

#[cfg(all(exact_native, exact_dialogs, exact_field_commands))]
#[test]
fn focus_after_show_modal_or_close_reaches_the_surface_the_action_left_on_top() {
    for source in [
        EDITOR.to_owned(),
        EDITOR.replace("    edits = edits + 1\n", ""),
    ] {
        let mut session = boot_app(&source).unwrap();
        let mut scene = wire::Mirror::default();
        assert!(focus_surfaces(&mut session, &mut scene).is_empty());
        let editor = scene.any_by_test_id("editor")[0];
        let query = scene.any_by_test_id("query")[0];
        let search = scene.by_test_id("search").unwrap();

        press(&mut session, &scene, "edit");
        assert_eq!(
            focus_surfaces(&mut session, &mut scene),
            [(query, Some(editor))],
            "the second field of the dialog opened by the same action"
        );

        let done = scene.any_by_test_id("done")[0];
        assert!(session.press(scene.revision, done, scene.nodes[&done].generation, 1));
        assert_eq!(
            focus_surfaces(&mut session, &mut scene),
            [(search, None)],
            "the page field once the same action closed the dialog"
        );
    }
}

#[cfg(all(exact_native, exact_dialogs, exact_field_commands))]
#[test]
fn neither_a_refused_dialog_revision_nor_a_refused_command_tail_replays_focus() {
    for refuse_tail in [false, true] {
        let mut session = boot_app(EDITOR).unwrap();
        let mut scene = wire::Mirror::default();
        assert!(focus_surfaces(&mut session, &mut scene).is_empty());
        press(&mut session, &scene, "edit");
        scene.apply(session.take_delta().unwrap());
        assert!(scene.reveals.is_empty());
        if refuse_tail {
            assert!(session.acknowledge_in_flight());
            scene.apply(session.take_delta().unwrap());
            let query = scene.any_by_test_id("query")[0];
            assert_eq!(scene.reveals, [[query, 3, 0, 0, 0, 0]]);
        }
        refuse_delivery(&mut session);
        assert!(focus_surfaces(&mut session, &mut scene).is_empty());
    }
}

#[cfg(all(exact_native, exact_dialogs, exact_field_commands))]
#[test]
fn a_dialog_invoker_and_theme_refresh_focus_the_new_surface() {
    let source = EDITOR
        .replace("    edits = edits + 1\n", "")
        .replace("    showModal(\"editor\")\n", "")
        .replace(
            "press=edit",
            r#"commandfor="editor" command="show-modal" press=edit"#,
        );
    let mut session = boot_app(&source).unwrap();
    let mut scene = wire::Mirror::default();
    assert!(focus_surfaces(&mut session, &mut scene).is_empty());
    let editor = scene.any_by_test_id("editor")[0];
    let query = scene.any_by_test_id("query")[0];
    for refresh in [true, false] {
        press(&mut session, &scene, "edit");
        if refresh {
            assert!(session.set_dark(true));
        }
        assert_eq!(
            focus_surfaces(&mut session, &mut scene),
            [(query, Some(editor))],
            "a previous close must not suppress a new open"
        );
        let done = scene.any_by_test_id("done")[0];
        assert!(session.press(scene.revision, done, scene.nodes[&done].generation, 1));
        assert_eq!(
            focus_surfaces(&mut session, &mut scene),
            [(scene.by_test_id("search").unwrap(), None)]
        );
    }
}

#[cfg(all(exact_native, exact_dialogs, exact_field_commands))]
#[test]
fn closing_focus_precedes_the_next_revision_from_the_close_handler() {
    let source = EDITOR
        .replace("  view:", "  action closed:\n    edits = edits + 1\n    focus(\"other\")\n  view:")
        .replace("      button \"Edit\"", "      input id=\"other\" aria-label=\"Other\" testId=\"other\" height=48\n      button \"Edit\"")
        .replace("closedby=", "close=closed closedby=");
    let mut session = boot_app(&source).unwrap();
    let mut scene = wire::Mirror::default();
    assert!(focus_surfaces(&mut session, &mut scene).is_empty());
    let search = scene.by_test_id("search").unwrap();
    let other = scene.by_test_id("other").unwrap();
    press(&mut session, &scene, "edit");
    focus_surfaces(&mut session, &mut scene);
    let done = scene.any_by_test_id("done")[0];
    assert!(session.press(scene.revision, done, scene.nodes[&done].generation, 1));
    scene.apply(session.take_delta().unwrap());
    assert!(scene.reveals.is_empty());
    let revision = scene.revision;
    assert!(session.take_delta().is_none());
    assert!(session.acknowledge_in_flight());
    scene.apply(session.take_delta().unwrap());
    assert_eq!(scene.revision, revision);
    assert!(scene.dialogs.as_ref().unwrap().open_stack.is_empty());
    assert_eq!(scene.reveals, [[search, 3, 0, 0, 0, 0]]);
    assert!(session.acknowledge_in_flight());
    assert_eq!(focus_surfaces(&mut session, &mut scene), [(other, None)]);
    assert!(scene.revision > revision);
}

#[cfg(all(exact_native, exact_android_canvas, exact_list_reveals))]
#[test]
fn the_canvas_answers_each_ticket_once() {
    const REVEAL_END: u32 = exact_scene::NativeEvent::RevealEnd as u32;
    let source = CHAPTERS
        .replace(
            "  action jump:",
            r#"  state log = ""
  action ended(chapter: string, outcome: string):
    log = `${log}${chapter} ${outcome}, `
  action jump:"#,
        )
        .replace(
            r#"behavior="smooth")"#,
            r#"behavior="smooth", then=ended("five"))"#,
        )
        .replace(
            r#"scrollIntoView("chapters", "absent")"#,
            r#"scrollIntoView("chapters", "absent", then=ended("absent"))"#,
        )
        .replace(
            "      text selected",
            "      text log testId=\"log\"\n      text selected",
        );
    let plan = contract::compile(&source).unwrap();
    exact_core_link::emit(&plan).unwrap();
    let mut session = boot_plan(&plan).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let root = scene.by_test_id("jump").unwrap();
    let answer = |session: &mut Session, scene: &mut wire::Mirror, value: &str| {
        // An older revision than the one now shown.
        let generation = scene.nodes[&root].generation;
        let ran = session.native_event(1, root, generation, REVEAL_END, value.into(), 2);
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let log = scene.by_test_id("log").unwrap();
        (ran, scene.nodes[&log].text.clone())
    };

    press(&mut session, &scene, "jump");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let &[[ticket, 16, 0, 0, 0, 0], [row, 1, 0, 3, 1, 0]] = scene.reveals.as_slice() else {
        panic!("expected a ticket before its reveal: {:?}", scene.reveals);
    };
    assert!(scene.texts_under(row).iter().any(|text| text == "five"));
    press(&mut session, &scene, "missing");
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let &[[absent, 16, 1, 0, 0, 0]] = scene.reveals.as_slice() else {
        panic!("expected a ticket alone: {:?}", scene.reveals);
    };
    assert_ne!(ticket, absent);

    for malformed in ["", "arrived", &format!("{ticket} done")] {
        assert_eq!(
            answer(&mut session, &mut scene, malformed),
            (false, String::new()),
            "{malformed}"
        );
    }
    let (ran, log) = answer(&mut session, &mut scene, &format!("{absent} removed"));
    assert!(ran);
    assert_eq!(log, "absent removed, ");
    let arrived = format!("{ticket} arrived");
    let (ran, log) = answer(&mut session, &mut scene, &arrived);
    assert!(ran);
    assert_eq!(log, "absent removed, five arrived, ");
    assert_eq!(answer(&mut session, &mut scene, &arrived), (false, log));
}

#[cfg(all(exact_android_canvas, exact_list_reveals, exact_dialogs))]
#[test]
fn scroll_by_after_show_modal_waits_for_the_dialog_and_never_runs_twice() {
    let source = r#"component App:
  action open:
    showModal("sheet")
    scrollBy("rows", 0, 40)
  view:
    column:
      button "Open" press=open testId="open"
      dialog id="sheet" testId="sheet":
        scroll id="rows" testId="rows" height=100:
          column height=500
"#;
    for refused in [false, true] {
        let (mut session, mut scene) = mount(source);
        press(&mut session, &scene, "open");
        scene.apply(session.take_delta().unwrap());
        assert!(scene.reveals.is_empty(), "the dialog has no window yet");
        if refused {
            refuse_delivery(&mut session);
        } else {
            assert!(session.acknowledge_in_flight());
        }
        let mut moved = Vec::new();
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
            let open = scene.dialogs.as_ref().unwrap().open_stack.len();
            moved.extend(scene.reveals.iter().map(|r| (r[0], r[1], open)));
        }
        let rows = scene.any_by_test_id("rows")[0];
        let once = [(rows, 17, 1)];
        assert_eq!(moved, if refused { &[][..] } else { &once[..] });
    }
}
