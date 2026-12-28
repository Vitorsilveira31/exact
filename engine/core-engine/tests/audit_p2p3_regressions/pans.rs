//! A pan on content that scrolls, and a pan that is turned off while a finger holds it.

use super::*;

#[cfg(exact_native)]
#[test]
fn pan_deltas_preserve_the_scroll_axis_and_release_velocity() {
    use exact_scene::{NativeEvent, Target, Transform};
    let plan = contract::compile(
        r#"component App:
  state dx = 0
  state dy = 0
  state speed = 0
  state cancelled = 0
  action restore:
    cancelled = cancelled + 1
  action move(x: number, y: number):
    dx = dx + x
    dy = dy + y
  action lift(x: number, y: number):
    speed = x - y
  view:
    column:
      view testId="drag" pan=move panrelease=lift pancancel=restore touch-action="pan-y" height=50
      view testId="free" pan=move height=50
      view testId="edge" direction="rtl" pan=move -exact-pan-start="inline-start 20.5px" height=50
      view testId="blocked" pan=move inert=true height=50
      view testId="scroll" touch-action="pan-x" height=50
"#,
    )
    .unwrap();
    let mut inputs = host(VIEWPORT);
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut engine = CoreEngine::new(&plan, 1, inputs).unwrap();
    engine.open("/").unwrap();
    let revision = engine.take_revision().unwrap().unwrap();
    let mut snap = Snapshot::default();
    snap.apply(&revision).unwrap();
    ack(&mut engine, &revision);
    let [drag, free, blocked, scroll] =
        ["drag", "free", "blocked", "scroll"].map(|id| find_node(&mut engine, id));
    let edge = find_node(&mut engine, "edge");
    let policy = |id| snap.row::<Transform>(id).unwrap().0.touch_action;
    assert_eq!(
        [policy(drag), policy(free), policy(scroll)],
        [3 | 4 | 8 | 16, 4, 2]
    );
    assert_eq!(policy(edge), (20.5f32.to_bits() << 1) | 64 | 4);
    let pan = NativeEvent::named("pan").unwrap();
    let mut send = |node, kind, value: &str| {
        let generation = snap.item(node).unwrap().node.generation;
        let target = Target::new(snap.header.revision, node, generation);
        let posted = engine.post(Event::Native {
            target,
            kind,
            request: 0,
            value: value.into(),
        });
        if posted == Verdict::Queued {
            engine.run()
        } else {
            posted
        }
    };
    assert_eq!(send(drag, pan, "-11.25,3"), Verdict::Accepted);
    assert_eq!(send(drag, pan, "3.5,-1"), Verdict::Accepted);
    assert_eq!(
        send(drag, NativeEvent::PanRelease, "678.5,-11"),
        Verdict::Accepted
    );
    #[cfg(exact_canvas_pans)]
    {
        // Android ends a contact once. Start a second drag before cancelling.
        assert_eq!(send(drag, NativeEvent::PanCancel, ""), Verdict::Dropped);
        assert_eq!(send(drag, pan, "0,0"), Verdict::Accepted);
    }
    assert_eq!(send(drag, NativeEvent::PanCancel, ""), Verdict::Accepted);
    assert_eq!(
        send(drag, NativeEvent::PanCancel, "0,0"),
        Verdict::AppRefused
    );
    assert_eq!(send(free, NativeEvent::PanCancel, ""), Verdict::Dropped);
    assert_eq!(send(free, NativeEvent::PanRelease, "1,2"), Verdict::Dropped);
    assert_eq!(send(scroll, pan, "1,2"), Verdict::Dropped);
    assert_eq!(send(blocked, pan, "1,2"), Verdict::Dropped);
    for invalid in ["1", "1,2,3", "NaN,0", "0,inf", "1e40,0", "0,-1e40"] {
        assert_eq!(send(drag, pan, invalid), Verdict::AppRefused, "{invalid}");
    }
    for (slot, expected) in [
        ("dx", -7.75),
        ("dy", 2.),
        ("speed", 689.5),
        ("cancelled", 1.),
    ] {
        assert_eq!(
            engine.slot_by_name(slot),
            Some(&exact_plan::Value::Number(expected))
        );
    }
}

#[cfg(exact_native)]
#[test]
fn a_pan_turned_off_during_a_contact_ends_it_with_one_cancellation() {
    use exact_plan::Value;
    use exact_scene::{NativeEvent, Target, Transform};
    let source = r#"component App:
  state drawing = false
  state moved = 0
  state ended = ""
  action move(dx: number, dy: number):
    moved = moved + dx
  action grade(vx: number, vy: number):
    ended = `${ended}release ${vx},`
  action restore:
    ended = `${ended}cancel,`
  action mode:
    drawing = !drawing
  view:
    column:
      view testId="card" height=80 pan=(drawing ? none : move) panrelease=grade pancancel=restore
      button "Mode" testId="mode" press=mode
"#;
    for (source, bits, end, next) in [
        (
            source.replace(" panrelease=grade pancancel=restore", ""),
            0,
            "",
            "",
        ),
        (source.to_owned(), 8 | 16, "cancel,", "release 3,"),
        (
            source.replace(" pancancel=restore", ""),
            8,
            "release 0,",
            "release 3,",
        ),
        (source.replace(" panrelease=grade", ""), 16, "cancel,", ""),
    ] {
        let mut inputs = host(VIEWPORT);
        inputs.column = exact_core_plan::StyleColumn::Ios;
        let mut engine = CoreEngine::new(&contract::compile(&source).unwrap(), 1, inputs).unwrap();
        engine.open("/").unwrap();
        let mut snap = Snapshot::default();
        let mut present = |engine: &mut CoreEngine| {
            let revision = engine.take_revision().unwrap().unwrap();
            snap.apply(&revision).unwrap();
            ack(engine, &revision);
            let card = find_node(engine, "card");
            let target = Target::new(
                snap.header.revision,
                card,
                snap.item(card).unwrap().node.generation,
            );
            (target, snap.row::<Transform>(card).unwrap().0.touch_action)
        };
        let run = |engine: &mut CoreEngine, event| match engine.post(event) {
            Verdict::Queued => engine.run(),
            verdict => verdict,
        };
        let send = |engine: &mut CoreEngine, target, kind, value: &str| {
            let (request, value) = (0, value.into());
            let event = Event::Native {
                target,
                kind,
                request,
                value,
            };
            run(engine, event)
        };
        let press = |engine: &mut CoreEngine| {
            let node = find_node(engine, "mode");
            assert_eq!(run(engine, Event::Press { node }), Verdict::Accepted);
        };
        let ended = |engine: &CoreEngine| engine.slot_by_name("ended").cloned();

        let (card, touch) = present(&mut engine);
        assert_eq!(touch, 4 | bits);
        assert_eq!(
            send(&mut engine, card, NativeEvent::Pan, "9,0"),
            Verdict::Accepted
        );
        // The lift arrives before the host presents the change.
        press(&mut engine);
        assert_eq!(
            send(&mut engine, card, NativeEvent::Pan, "5,0"),
            Verdict::Dropped
        );
        if bits != 0 {
            let lift = send(&mut engine, card, NativeEvent::PanRelease, "70,0");
            assert_eq!(lift, Verdict::Accepted);
        }
        assert_eq!(engine.slot_by_name("moved"), Some(&Value::Number(9.)));
        assert_eq!(ended(&engine), Some(Value::str(end)));

        // The same view is presented without its pan, and later with it.
        let (off, touch) = present(&mut engine);
        assert_eq!(
            (off.node, off.generation, touch),
            (card.node, card.generation, bits)
        );
        press(&mut engine);
        let (on, touch) = present(&mut engine);
        assert_eq!(
            (on.node, on.generation, touch),
            (card.node, card.generation, 4 | bits)
        );
        assert_eq!(
            send(&mut engine, on, NativeEvent::Pan, "1,0"),
            Verdict::Accepted
        );
        send(&mut engine, on, NativeEvent::PanRelease, "3,0");
        assert_eq!(ended(&engine), Some(Value::str(&format!("{end}{next}"))));
    }
}
