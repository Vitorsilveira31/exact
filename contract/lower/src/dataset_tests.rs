use super::{is_word, reserved};

#[test]
fn thumb_transition_is_one_literal_shadow_easing() {
    assert!(super::part_value("transition", "box-shadow 110ms ease"));
    for other in [
        "all 1s",
        "width 1s",
        "box-shadow 1s, opacity 1s",
        "box-shadow 1s; color:red",
        "box-shadow 1s\n",
    ] {
        assert!(!super::part_value("transition", other), "{other}");
    }
}

#[test]
fn words_are_lowercase_html_data_names() {
    for ok in ["title", "trailing", "large-title", "h1", "a-b2-c"] {
        assert!(is_word(ok), "{ok}");
    }
    for bad in ["", "Title", "-x", "x-", "x--y", "1x", "x_y", "x.y"] {
        assert!(!is_word(bad), "{bad}");
    }
}

#[test]
fn words_a_host_writes_are_reserved() {
    for taken in [
        "testid",
        "view",
        "exact",
        "exact-id",
        "bitmap-width",
        "nativeviewprops",
        "native",
        "dataset",
        "decorations",
        "decoration-styles",
        "decorationstyles",
        "scroll",
    ] {
        assert!(reserved(taken), "{taken}");
    }
    for free in [
        "title",
        "trailing",
        "tint",
        "large-title",
        "exactly",
        "id",
        "value",
        "mode",
    ] {
        assert!(!reserved(free), "{free}");
    }
}

#[test]
fn gesture_attr_lowers_to_exact_gesture_dataset_and_refuses_invalid_dsl() {
    let lower_src = |src: &str| {
        let file = contract_syntax::parse(src).expect("parse");
        let checked = contract_types::check(&file, crate::tags::style).expect("type check");
        let analysis = contract_analyze::check(&checked).expect("analyze");
        crate::lower(&checked, &analysis, None)
    };

    let ok_src = r#"component App
  view
    column gesture="detents(translate, 0, 300, 600, resistance=0.2, scroll=yield)"
      text "Sheet"
"#;
    let plan = lower_src(ok_src).expect("valid gesture DSL must lower");
    let has_dataset = (0..plan.bindings.len()).any(|i| {
        let b = plan.binding(exact_plan::BindingsId(i as u32));
        b.kind == exact_plan::BindingKind::Prop
            && b.id == exact_kernel_style::PropId::Dataset as u16
    });
    assert!(
        has_dataset,
        "gesture attr must emit PropId::Dataset binding"
    );
    let has_key =
        (0..plan.strings.len()).any(|i| plan.str(exact_plan::StrId(i as u32)) == "exact-gesture");
    assert!(
        has_key,
        "dataset binding must carry reserved key exact-gesture"
    );

    // Unsorted detents must fail closed at compile time with lower-gesture-spec.
    let bad_detents = r#"component App
  view
    column gesture="detents(translate, 300, 100)"
      text "Broken"
"#;
    let err = lower_src(bad_detents).expect_err("unsorted detents must fail closed");
    assert_eq!(err.id, "lower-gesture-spec", "got {err:?}");

    // Combinator cycle must fail closed at compile time.
    let bad_cycle = r#"component App
  view
    column gesture="tap(); pan(); sequence(0, 1); require-failure(0, 1)"
      text "Cycle"
"#;
    let cyc_err = lower_src(bad_cycle).expect_err("combinator cycle must fail closed");
    assert_eq!(cyc_err.id, "lower-gesture-spec", "got {cyc_err:?}");
}

#[test]
fn every_gesture_that_a_choice_can_take_is_checked() {
    let lower = |gesture: &str| {
        let src = format!(
            "component App:\n  state cues = true\n  state side = 0\n  state mode = \"card\"\n  view:\n    box gesture=({gesture})\n"
        );
        let file = contract_syntax::parse(&src).unwrap();
        let checked = contract_types::check(&file, crate::tags::style).unwrap();
        let analysis = contract_analyze::check(&checked).unwrap();
        crate::lower(&checked, &analysis, None).map(|_| ())
    };
    for valid in [
        r#"cues ? "swipe(both, knee=64, haptic=both)" : "swipe(both, knee=64, haptic=none)""#,
        r#"cues ? "swipe(both, haptic=outward)" : """#,
        r#"cues ? (side > 0 ? "swipe(right)" : "swipe(left)") : """#,
        r#"match parseNumber("1") { case some(n) => "swipe(right)", case none => "" }"#,
    ] {
        lower(valid).unwrap();
    }
    for (invalid, reason) in [
        (
            r#"cues ? "swipe(both)" : "swipe(both, haptic=loud)""#,
            "haptic must be outward, both, or none",
        ),
        (
            r#"cues ? "swipe(both, knee=0%)" : "swipe(both)""#,
            "over 0%",
        ),
        (
            r#"cues ? "" : (side > 0 ? "swipe(up)" : "swipe(left)")"#,
            "swipe direction",
        ),
        (r#"cues ? " " : "swipe(left)""#, "must not be empty"),
        (
            r#"match parseNumber("1") { case some(n) => "swipe(left)", case none => "swipe(up)" }"#,
            "swipe direction",
        ),
        (
            r#"match mode { case "card" => "swipe(left)", case _ => "swipe(up)" }"#,
            "swipe direction",
        ),
    ] {
        let error = lower(invalid).unwrap_err();
        assert_eq!(error.id, "lower-gesture-spec", "{invalid}");
        assert!(error.message.contains(reason), "{invalid}: {error:?}");
    }
}

#[test]
fn tap_event_only_belongs_to_a_position_handler() {
    let own = r#"type TapEvent = { x: number, y: number }
component App:
  state point = TapEvent(x=3, y=7)
  action zoom:
    point = TapEvent(x=4, y=9)
  view:
    column gesture="tap(taps=2)" dblclick=zoom:
      text point.x.toString()
"#;
    let check = |src: &str| {
        let file = contract_syntax::parse(src).unwrap();
        contract_types::check(&file, crate::tags::style).map(|_| ())
    };
    check(own).unwrap();
    check(
        r#"component App:
  action zoom(e: TapEvent):
    let x = e.offsetX
  view:
    Photo(onZoom=zoom)
component Photo(onZoom: action(TapEvent)):
  view:
    box gesture="tap(taps=2)" dblclick=onZoom
"#,
    )
    .unwrap();
    let conflict = own.replace("action zoom:", "action zoom(e: TapEvent):");
    let pan = own
        .replace("TapEvent", "PanEvent")
        .replace("dblclick", "panrelease")
        .replace("tap(taps=2)", "pan");
    let own_pan = pan.replace("action zoom:", "action zoom(vx: number, vy: number):");
    check(&own_pan).unwrap();
    let pan_conflict = own_pan.replace("vy: number", "vy: number, e: PanEvent");
    for (source, record) in [(conflict, "TapEvent"), (pan_conflict, "PanEvent")] {
        let error = check(&source).unwrap_err();
        assert_eq!(error.id, "type-handler-payload");
        assert!(error.message.contains("rename") && error.message.contains(record));
    }
    let unrelated = "component App:\n  state point: TapEvent = 3\n  view:\n    text \"Hi\"\n";
    assert_eq!(check(unrelated).unwrap_err().id, "type-unknown");
}

#[test]
fn gesture_commit_pairing_and_refusals() {
    let lower_src = |src: &str| {
        let file = contract_syntax::parse(src).expect("parse");
        let checked = contract_types::check(&file, crate::tags::style).expect("type check");
        let analysis = contract_analyze::check(&checked).expect("analyze");
        crate::lower(&checked, &analysis, None)
    };

    // Valid pairings: swipe, detents(translate)->detentrelease, detents(height)->heightrelease,
    // and photo-transform->transformrelease (relaxed without transformgeometry!).
    let ok = r#"component App
  state count = 0
  state detent = 0
  state h = 200
  state scale = 1
  action onRight
    count = count + 1
  action onLeft
    count = count - 1
  action onDetent(target: number, velocity: number)
    detent = target
  action onHeight(height: number, velocity: number)
    h = height
  action onTransform(x: number, y: number, s: number, vx: number, vy: number, vs: number)
    scale = s
  action zoom(e: TapEvent)
    scale = e.offsetX + e.offsetY
  action drop(id: number, vx: number, vy: number, e: PanEvent)
    count = e.clause == 1 ? id + e.dy : e.dx
  view
    column
      column gesture="pan(x, cross-slop=30); pan(y, slop=30, cross-slop=12)" panrelease=drop(7)
        text "Page"
      column gesture="tap(taps=2)" dblclick=zoom
        text "Zoom"
      column gesture="swipe(both, knee=64, commit=110)" swiperight=onRight swipeleft=onLeft
        text "Swipe"
      column gesture="detents(translate, -220, -110, 0)" detentrelease=onDetent
        text "Sheet"
      column gesture="detents(height, 100, 300, 500)" heightrelease=onHeight
        text "Drawer"
      column gesture="photo-transform(min-scale=0.6, max-scale=3.0)" transformrelease=onTransform
        text "Photo"
"#;
    for gesture in [
        "",
        r#"gesture=(count == 0 ? "tap(taps=2)" : "swipe(left)")"#,
    ] {
        let bad = ok.replace(r#"gesture="tap(taps=2)""#, gesture);
        assert_eq!(lower_src(&bad).unwrap_err().id, "lower-gesture-handler");
    }
    // Only a clause of a literal declaration has the travel and index of a `PanEvent`.
    let pans = r#"gesture="pan(x, cross-slop=30); pan(y, slop=30, cross-slop=12)""#;
    for gesture in [
        "".to_string(),
        r#"gesture="tap(taps=2)""#.into(),
        r#"gesture=(count == 0 ? "pan(x)" : "pan(y)")"#.into(),
        format!("{pans} pan=onDetent"),
    ] {
        let bad = ok.replace(pans, &gesture);
        assert_eq!(lower_src(&bad).unwrap_err().id, "lower-gesture-handler");
    }
    let plan = lower_src(ok).expect("valid gesture commit pairings must lower");
    assert!(plan
        .handlers
        .iter()
        .any(|h| h.event == exact_plan::EventKind::Detentrelease));
    assert!(plan
        .handlers
        .iter()
        .any(|h| h.event == exact_plan::EventKind::Transformrelease));

    // Mismatched swipe(right) + swipeleft must fail closed with lower-gesture-handler.
    let bad_swipe = r#"component App
  action onLeft
    let x = 1
  view
    column gesture="swipe(right, knee=64)" swipeleft=onLeft
      text "Bad"
"#;
    let err = lower_src(bad_swipe).expect_err("swipe(right) + swipeleft must fail");
    assert_eq!(err.id, "lower-gesture-handler", "got {err:?}");

    // Mismatched detents(translate) + heightrelease must fail closed.
    let bad_detent = r#"component App
  action onH(height: number, velocity: number)
    let x = height
  view
    column gesture="detents(translate, -200, 0)" heightrelease=onH
      text "Bad"
"#;
    let err = lower_src(bad_detent).expect_err("detents(translate) + heightrelease must fail");
    assert_eq!(err.id, "lower-gesture-handler", "got {err:?}");

    // Combining pan= with gesture="detents(...)" must fail closed.
    let bad_pan = r#"component App
  action onPan(dx: number, dy: number)
    let x = dx
  view
    column gesture="detents(translate, -200, 0)" pan=onPan
      text "Bad"
"#;
    let err = lower_src(bad_pan).expect_err("pan + detents must fail");
    assert_eq!(err.id, "lower-gesture-handler", "got {err:?}");
}
