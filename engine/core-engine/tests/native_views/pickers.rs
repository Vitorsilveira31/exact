use super::*;

// Android draws its own picker button. The other hosts disable the system picker.
const LOCKED: u32 = if cfg!(exact_android_canvas) {
    exact_scene::flag::FIELDREADONLY
} else {
    exact_scene::flag::DISABLED
};

fn locks(scene: &Snapshot, id: u32) -> u32 {
    let flags = exact_scene::flag::FIELDREADONLY | exact_scene::flag::DISABLED;
    scene.item(id).unwrap().node.flags & flags
}

#[test]
fn date_picker_publishes_iso_dates_and_delivers_both_events() {
    check_picker(
        "date",
        Kind::Date,
        "2024-02-29",
        "2024-01-01",
        "2024-12-31",
        (24, 19723., 20088.),
        "2024-03-10",
    );
}

#[test]
fn time_picker_publishes_clock_minutes_and_delivers_both_events() {
    check_picker(
        "time",
        Kind::Time,
        "12:30",
        "00:00",
        "23:59",
        (24, 0., 1439.),
        "00:01",
    );
}

#[test]
fn date_time_picker_publishes_exact_minutes_and_delivers_both_events() {
    // 23:30 on day 20826 and 01:00 on the next day.
    check_picker(
        "datetime-local",
        Kind::DateTimeLocal,
        "2027-01-08T23:45",
        "2027-01-08T23:30",
        "2027-01-09T01:00",
        (24 | 1410 << 10 | 60 << 21, 20826., 20827.),
        "2027-01-09T00:30",
    );
}

fn check_picker(
    control: &str,
    kind: Kind,
    initial: &str,
    min: &str,
    max: &str,
    limits: (u32, f32, f32),
    changed: &str,
) {
    use exact_engine_api::{ShownInput, ShownInputs};
    let plan = contract::compile(&format!(r#"component App:
  state day = "{initial}"
  state log = ""
  action edit(v: string):
    day = v
    log = "input " + v
  action commit(label: string, v: string, e: InputEvent):
    if e.value == v && !e.checked:
      log = log + label + e.value
  view:
    column:
      input type="{control}" value=day min="{min}" max="{max}" input=edit change=commit(" change ") aria-label="Sample date" testId="day"
      input type="{control}" value=day readonly=true aria-label="Fixed" testId="fixed"
      text log testId="log"
"#)).unwrap();
    let mut engine = CoreEngine::new(
        plan,
        1,
        HostInputs {
            viewport: exact_engine_api::DEFAULT_VIEWPORT,
            platform: Box::new(FixedMeasure),
            column: StyleColumn::Ios,
        },
    )
    .unwrap();
    let identity = engine.shown_identity();
    let mut scene = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut scene);
    let mut find = |name: &str| {
        let Ok(Answered::Node(Some(id))) = engine.sync(Question::Find {
            test_id: name.into(),
        }) else {
            panic!("missing {name}")
        };
        id
    };
    let day = find("day");
    let log = find("log");
    let fixed = find("fixed");
    let node = scene.item(day).unwrap().node;
    assert_eq!(node.kind, kind as u32);
    assert_eq!(
        scene.row::<exact_scene::Text>(day).map(|r| r.1.as_str()),
        Some(initial)
    );
    assert_eq!((locks(&scene, day), locks(&scene, fixed)), (0, LOCKED));
    let bounds = scene.row::<exact_scene::FormControl>(day).unwrap().0;
    assert_eq!((bounds.flags, bounds.min, bounds.max), limits);
    let target = Target::new(scene.header.revision, day, node.generation);
    assert!(scene.accepts_target(&target));
    assert_eq!(scene.name(day).as_deref(), Some("Sample date"));
    for kind in [NativeEvent::ControlInput, NativeEvent::ControlChange] {
        let event = Event::Native {
            target,
            kind,
            value: changed.into(),
            request: 0,
        };
        assert_eq!(
            engine.post_shown(
                identity,
                target.revision,
                target.generation,
                ShownInput::from(event)
            ),
            Verdict::Queued
        );
    }
    for _ in 0..2 {
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
    }
    assert_eq!(scene.row::<exact_scene::Text>(day).unwrap().1, changed);
    assert_eq!(
        scene.row::<exact_scene::Text>(log).unwrap().1,
        format!("input {changed} change {changed}")
    );
}

#[test]
fn a_displayed_picker_is_held_to_its_bounds_and_step() {
    let accepts = |kind: Kind, attrs: &str, text: &str| {
        let control = match kind {
            Kind::Time => "time",
            Kind::Date => "date",
            _ => "datetime-local",
        };
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    input type=\"{control}\" {attrs} aria-label=\"At\" testId=\"at\"\n"
        ))
        .unwrap();
        let mut engine = CoreEngine::new(
            plan,
            1,
            HostInputs {
                viewport: exact_engine_api::DEFAULT_VIEWPORT,
                platform: Box::new(FixedMeasure),
                column: StyleColumn::Ios,
            },
        )
        .unwrap();
        let mut scene = Snapshot::default();
        engine.open("/").unwrap();
        apply_next(&mut engine, &mut scene);
        let Ok(Answered::Node(Some(id))) = engine.sync(Question::Find {
            test_id: "at".into(),
        }) else {
            panic!("missing at")
        };
        let bounds = scene.row::<exact_scene::FormControl>(id).unwrap().0;
        (
            <CoreEngine>::picker_accepts(kind, text, &bounds),
            bounds.step,
        )
    };
    let night = r#"min="2027-01-08T23:30" max="2027-01-09T01:00""#;
    let quarters = r#"min="08:00" step="900""#;
    let half_hours = r#"min="1969-12-31T22:30" step="1800""#;
    for (kind, attrs, step, texts) in [
        (
            Kind::DateTimeLocal,
            night,
            0.,
            &[
                ("2027-01-08T23:29", false),
                ("2027-01-08T23:30", true),
                ("2027-01-08T00:30", false),
                ("2027-01-09T00:30", true),
                ("2027-01-09T01:00", true),
                ("2027-01-09T01:01", false),
                ("2027-01-09", false),
                ("", true),
            ][..],
        ),
        (
            Kind::DateTimeLocal,
            r#"min="1970-01-01T00:00""#,
            0.,
            &[("1969-12-31T23:59", false), ("1970-01-01T00:00", true)],
        ),
        (
            Kind::DateTimeLocal,
            r#"max="1969-12-31T23:58""#,
            0.,
            &[("1969-12-31T23:58", true), ("1969-12-31T23:59", false)],
        ),
        (
            Kind::Time,
            quarters,
            15.,
            &[
                ("08:00", true),
                ("08:07", false),
                ("08:15", true),
                ("07:45", false),
                ("", true),
            ],
        ),
        (
            Kind::Time,
            r#"step="600""#,
            10.,
            &[("08:10", true), ("08:15", false)],
        ),
        (
            Kind::DateTimeLocal,
            half_hours,
            30.,
            &[
                ("1969-12-31T23:00", true),
                ("1969-12-31T23:15", false),
                ("1970-01-01T00:30", true),
            ],
        ),
    ] {
        for &(text, inside) in texts {
            assert_eq!(
                accepts(kind, attrs, text),
                (inside, step),
                "{attrs}: {text}"
            );
        }
    }
}

#[test]
fn events_queued_before_a_picker_locks_are_dropped() {
    use exact_engine_api::{ShownInput, ShownInputs};
    let routed = "routes nav:\n  home \"/\"\n";
    for (routes, change) in [("", "change=late"), ("", ""), (routed, "change=late")] {
        for (control, held, chosen) in [
            ("date", "2024-02-29", "2024-03-10"),
            ("time", "12:30", "00:01"),
            ("datetime-local", "2024-02-29T12:30", "2024-03-10T00:01"),
        ] {
            let plan = contract::compile(&format!(
                r#"{routes}component App:
  state held = "{held}"
  state locked = false
  state opened = false
  action hold(v: string):
    held = v
    locked = true
  action late(v: string):
    held = ""
  action menu:
    opened = true
  view:
    column:
      input type="{control}" value=held readonly=locked input=hold {change} contextmenu=menu aria-label="Held" testId="held"
"#
            ))
            .unwrap();
            let mut engine = CoreEngine::new(
                plan,
                1,
                HostInputs {
                    viewport: exact_engine_api::DEFAULT_VIEWPORT,
                    platform: Box::new(FixedMeasure),
                    column: StyleColumn::Ios,
                },
            )
            .unwrap();
            let identity = engine.shown_identity();
            let mut scene = Snapshot::default();
            engine.open("/").unwrap();
            apply_next(&mut engine, &mut scene);
            let Ok(Answered::Node(Some(id))) = engine.sync(Question::Find {
                test_id: "held".into(),
            }) else {
                panic!("missing held")
            };
            let generation = scene.item(id).unwrap().node.generation;
            let target = Target::new(scene.header.revision, id, generation);
            for (kind, value) in [
                (NativeEvent::ControlInput, chosen),
                (NativeEvent::ControlChange, chosen),
                (NativeEvent::ControlInput, held),
                (NativeEvent::Contextmenu, ""),
            ] {
                let event = Event::Native {
                    target,
                    kind,
                    value: value.into(),
                    request: 0,
                };
                let input = ShownInput::from(event);
                assert_eq!(
                    engine.post_shown(identity, target.revision, target.generation, input),
                    Verdict::Queued
                );
            }
            // Nothing is published until every event has run.
            assert_eq!(engine.run(), Verdict::Accepted);
            assert_eq!(engine.run(), Verdict::Dropped, "change {control} {routes}");
            assert_eq!(engine.run(), Verdict::Dropped, "input {control} {routes}");
            // A routed app checks its shown target against the revision still to publish.
            let menu = if routes.is_empty() || cfg!(exact_android_canvas) {
                Verdict::Accepted
            } else {
                Verdict::Dropped
            };
            assert_eq!(engine.run(), menu, "{control} {routes}");
            apply_next(&mut engine, &mut scene);
            assert_eq!(scene.row::<exact_scene::Text>(id).unwrap().1, chosen);
            assert_eq!(locks(&scene, id), LOCKED);
        }
    }
}
