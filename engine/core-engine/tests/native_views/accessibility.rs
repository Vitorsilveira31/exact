#[test]
fn advisory_updates_use_the_selected_property() {
    let plan = contract::compile(
        r#"component App:
  state count = 0
  state hint = "First"
  state enabled = true
  action step:
    hint = count == 0 ? "Second" : ""
    count = count + 1
  view:
    column:
      button "Share" testId="button" title=(count == 0 ? "Share" : "Send") aria-description=hint press=step
      input aria-label="Name" testId="field" title="Editor" aria-description=hint
      input type="checkbox" switch bind=enabled aria-label="Daily reminder" testId="switch" aria-description=hint
      text "Guide" href="/guide" testId="link" aria-description=hint
      column role="img" aria-label="Chart" testId="image" aria-description=hint
      image "symbol:star" alt="Star" testId="star" aria-description=hint
      image "symbol:star" alt="" testId="decoration" aria-description=hint
"#,
    )
    .unwrap();
    let names = [
        "button",
        "field",
        "switch",
        "link",
        "image",
        "star",
        "decoration",
    ];
    let (mut engine, mut scene, nodes) = mount(plan, &names);
    for (step, hint) in [Some("First"), Some("Second"), None]
        .into_iter()
        .enumerate()
    {
        if step > 0 {
            assert_eq!(
                engine.post(Event::Press { node: nodes[0] }),
                Verdict::Queued
            );
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        for (&node, name) in nodes.iter().zip(names) {
            let expected = match name {
                "decoration" => None,
                _ if cfg!(exact_advisory) => hint,
                "button" => Some(if step == 0 { "Share" } else { "Send" }),
                "field" => Some("Editor"),
                _ => None,
            };
            let actual = scene
                .row::<exact_scene::AdvisoryTitle>(node)
                .map(|r| r.1.as_str());
            assert_eq!(actual, expected, "{name} at step {step}");
        }
    }
}

#[test]
fn a_stepper_moves_by_whole_steps_and_stops_at_the_last() {
    use exact_scene::{FormControl, Text};
    let plan = contract::compile(
        r#"component Deck:
  state perDay = 10
  state log = ""
  action choose(n: number):
    perDay = n
  action commit(n: number):
    log = `${log}${n} `
  view:
    column:
      input type="range" appearance="-exact-stepper" min=5 max=32 step=5 value=perDay input=choose change=commit aria-label="New cards" aria-valuetext=`${perDay} cards` testId="deck"
      text log testId="log"
"#,
    )
    .unwrap();
    let (mut engine, mut scene, ids) = mount(plan, &["deck", "log"]);
    let deck = scene.item(ids[0]).unwrap().node;
    assert_eq!(Kind::of(deck.kind), Some(Kind::Stepper));
    for (sent, kept, spoken) in [("15", 15., "15 cards"), ("32", 30., "30 cards")] {
        for kind in [NativeEvent::ControlInput, NativeEvent::ControlChange] {
            let event = Event::Native {
                target: Target::new(scene.header.revision, deck.node, deck.generation),
                kind,
                request: 0,
                value: sent.into(),
            };
            assert_eq!(engine.post(event), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            apply_next(&mut engine, &mut scene);
        }
        let row = scene.row::<FormControl>(deck.node).unwrap().0;
        assert_eq!((row.value, row.min, row.max, row.step), (kept, 5., 32., 5.));
        assert_eq!(scene.row::<Text>(deck.node).unwrap().1, spoken);
    }
    assert_eq!(scene.row::<Text>(ids[1]).unwrap().1, "15 30 ");
}

/// Bit 9 says that there is a neutral value, and bits 10 to 31 say where on the track it is.
#[test]
fn slider_neutral_value_follows_its_bounds_and_clears_without_moving_the_thumb() {
    use exact_scene::FormControl;
    let plan = contract::compile(
        r#"component Player:
  state slowest = 0.5
  state anchor = "1"
  action widen:
    slowest = 0
  action leave:
    anchor = "5"
  action clear:
    anchor = ""
  view:
    column:
      input type="range" min=slowest max=2 step=0.25 value=1.25 -exact-neutral-value=anchor aria-label="Speed" testId="speed"
      button "Widen" press=widen testId="widen"
      button "Leave" press=leave testId="leave"
      button "Clear" press=clear testId="clear"
"#,
    )
    .unwrap();
    let (mut engine, mut scene, ids) = mount(plan, &["speed", "widen", "leave", "clear"]);
    let neutral = |scene: &Snapshot| {
        let row = scene.row::<FormControl>(ids[0]).unwrap().0;
        assert_eq!((row.value, row.max, row.step), (1.25, 2., 0.25));
        assert_eq!(row.flags & 511, 4);
        let part = f64::from(row.flags >> 10) / f64::from(u32::MAX >> 10);
        (row.flags & (1 << 9) != 0).then_some((part * 1e6).round())
    };
    assert_eq!(neutral(&scene), Some(333_333.));
    for (button, expected) in [(1, Some(500_000.)), (2, Some(1_000_000.)), (3, None)] {
        assert_eq!(
            engine.post(Event::Press { node: ids[button] }),
            Verdict::Queued
        );
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        assert_eq!(neutral(&scene), expected);
    }
}

#[test]
fn slider_value_text_follows_the_page_and_clears_without_moving_the_thumb() {
    use exact_scene::{FormControl, Text};
    let plan = contract::compile(
        r#"component Seek:
  state page = 2
  state describe = true
  action choose(n: number):
    page = n
  action clear:
    describe = false
  view:
    column:
      input type="range" min=1 max=5 step=1 value=page input=choose aria-label="Page" aria-valuetext=(describe ? `${page} of 5` : "") testId="page"
      button "Clear" press=clear testId="clear"
"#,
    ).unwrap();
    let (mut engine, mut scene, ids) = mount(plan, &["page", "clear"]);
    let page = scene.item(ids[0]).unwrap().node;
    assert_eq!(scene.row::<Text>(page.node).unwrap().1, "2 of 5");
    let choose = Event::Native {
        target: Target::new(scene.header.revision, page.node, page.generation),
        kind: NativeEvent::ControlInput,
        request: 0,
        value: "3".into(),
    };
    let clear = Event::Press { node: ids[1] };
    for (event, expected) in [(choose, Some("3 of 5")), (clear, None)] {
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
        let text = scene.row::<Text>(page.node).map(|r| r.1.as_str());
        assert_eq!(text, expected);
        assert_eq!(scene.row::<FormControl>(page.node).unwrap().0.value, 3.);
    }
}
