use super::*;
use exact_core_engine::forms::Choices;

#[test]
fn seeded_select_matches_a_live_option_with_a_distinct_value() {
    let plan = contract::compile(include_str!(
        "../../../../host/macos/tests/select/app.contract"
    ))
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let update = |engine: &mut exact_core_engine::CoreEngine, scene: &mut Snapshot| {
        let ack = received(engine, scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    };
    update(&mut engine, &mut scene);
    let find = |name: &str| {
        scene
            .reading_order()
            .into_iter()
            .find(|&id| scene.name(id).as_deref() == Some(name))
            .unwrap()
    };
    let (popup, hours, lock) = (find("Pickup"), find("Hours"), find("Lock"));
    let first = Choices::read(&scene, popup).expect("choices for the displayed select");
    let rows = &first.options;
    assert_eq!(first.selected, Some(1));
    assert_eq!(rows.len(), 7);
    assert_eq!(rows[0].title, rows[1].title);
    assert_eq!(rows[0].value, "west");
    assert_eq!(rows[1].value, "east");
    assert_eq!(rows[3].value, "");
    assert_eq!(rows[4].value, "Museum");
    assert_eq!(rows[5].value, "\u{304c}");
    assert_eq!(rows[6].value, "\u{304b}\u{3099}");
    assert!(!rows[2].enabled);
    assert!(!engine.choose(popup, &rows[2]).unwrap());
    assert!(!engine.choose(lock, &rows[0]).unwrap());
    let mut fake = rows[0].clone();
    fake.value = "east".into();
    assert!(!engine.choose(popup, &fake).unwrap());
    for &i in &[0, 3, 5, 6] {
        assert!(engine.choose(popup, &rows[i]).unwrap());
        update(&mut engine, &mut scene);
        assert_eq!(Choices::read(&scene, popup).unwrap().selected, Some(i));
    }
    let press = |node, engine: &mut exact_core_engine::CoreEngine, scene: &mut Snapshot| {
        assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        update(engine, scene);
    };
    press(hours, &mut engine, &mut scene);
    let now = Choices::read(&scene, popup).unwrap();
    assert_eq!(now.options[2].title, "Park open");
    assert!(!engine.choose(popup, &rows[2]).unwrap());
    assert!(engine.choose(popup, &now.options[2]).unwrap());
    update(&mut engine, &mut scene);
    press(hours, &mut engine, &mut scene);
    let closed = Choices::read(&scene, popup).unwrap();
    assert_eq!(closed.selected, Some(2));
    assert!(!closed.options[2].enabled);
    assert!(!engine.choose(popup, &now.options[2]).unwrap());
    press(lock, &mut engine, &mut scene);
    assert!(!engine.choose(popup, &rows[0]).unwrap());
}

#[test]
fn a_choice_keeps_its_value_beside_an_accessible_name() {
    let plan = contract::compile(
        r#"component App:
  state deck = "deck-42"
  state short = "Arc."
  view:
    column:
      select bind=deck aria-label="Deck":
        option "Current" aria-label="Current deck"
        option short value="deck-42" aria-label="Archived"
        option (short == "" ? "All" : "") value="" aria-label="Every deck"
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let ack = received(&mut engine, &mut scene);
    assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    let select = scene.item(scene.tables().roots[0]).unwrap().children[0];
    let choices = Choices::read(&scene, select).unwrap();
    let rows = choices.options.iter().map(|c| (&*c.title, &*c.value));
    assert_eq!(
        Vec::from_iter(rows),
        [("Current", "Current"), ("Arc.", "deck-42"), ("", "")]
    );
    assert_eq!(choices.selected, Some(1));
    for i in [0, 2] {
        assert!(engine.choose(select, &choices.options[i]).unwrap());
        let ack = received(&mut engine, &mut scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
        assert_eq!(Choices::read(&scene, select).unwrap().selected, Some(i));
    }
}

#[test]
fn an_option_in_a_group_is_chosen_by_its_value() {
    use exact_core_engine::forms::MenuRow::{GroupEnd, Heading, Option};
    let plan = contract::compile(
        r#"component App:
  state kind = "basic"
  state offline = false
  state heading = "Suggested"
  action leave:
    offline = true
    heading = "Offline"
  view:
    column:
      select bind=kind aria-label="Type":
        optgroup label="Installed":
          option "Basic" value="basic"
          option "Cloze" value="cloze"
        optgroup label="Empty":
          if offline:
            option "Never" value="never"
        optgroup label=heading disabled=offline:
          option value="listening":
            text "Listening"
            text "Audio on front"
          option value="reading":
            text "Listening"
            text "Transcript on front"
        option "None" value=""
      button "Leave" press=leave
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let update = |engine: &mut exact_core_engine::CoreEngine, scene: &mut Snapshot| {
        let ack = received(engine, scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    };
    update(&mut engine, &mut scene);
    let column = scene.item(scene.tables().roots[0]).unwrap();
    let (select, leave) = (column.children[0], column.children[1]);
    let first = Choices::read(&scene, select).unwrap();
    let all = &first.options;
    let rows: Vec<_> = first.rows().collect();
    assert_eq!(
        rows,
        [
            Heading("Installed"),
            Option(0, &all[0]),
            Option(1, &all[1]),
            Heading("Suggested"),
            Option(2, &all[2]),
            Option(3, &all[3]),
            GroupEnd,
            Option(4, &all[4]),
        ]
    );
    assert_eq!(all[2].lines(), ("Listening", Some("Audio on front")));
    assert_eq!(all[1].lines(), ("Cloze", None));
    for (i, value) in [(2, "listening"), (3, "reading"), (4, ""), (0, "basic")] {
        assert_eq!(all[i].value, value);
        assert!(engine.choose(select, &all[i]).unwrap(), "{value}");
        update(&mut engine, &mut scene);
        assert_eq!(Choices::read(&scene, select).unwrap().selected, Some(i));
    }

    assert_eq!(engine.post(Event::Press { node: leave }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    // The menu that is still open offers an option that its group has disabled since.
    assert!(!engine.choose(select, &all[2]).unwrap());
    update(&mut engine, &mut scene);
    let now = Choices::read(&scene, select).unwrap();
    assert_eq!(
        now.groups.iter().map(|g| &*g.label).collect::<Vec<_>>(),
        ["Installed", "Empty", "Offline"]
    );
    assert_eq!(
        now.options.iter().map(|c| c.enabled).collect::<Vec<_>>(),
        [true, true, true, false, false, true]
    );
}

#[test]
fn control_edits_supply_the_input_event() {
    use exact_core_engine::forms::ControlEdit;
    let plan = contract::compile(
        r#"component App:
  state done = false
  state news = true
  state level = 10
  state size = "s"
  state log = ""
  action note(e: InputEvent):
    log = e.value + (e.checked ? " on " : " off ") + e.selectionDirection
  action flip(checked: bool, e: InputEvent):
    done = checked
    note(e)
  action subscribe(checked: bool, e: InputEvent):
    news = checked
    note(e)
  action slide(value: number, e: InputEvent):
    level = value
    note(e)
  action fit(value: string, e: InputEvent):
    size = value
    note(e)
  view:
    column:
      input type="checkbox" checked=done change=flip aria-label="Done"
      input type="checkbox" switch checked=news value=(news ? "weekly" : "") input=subscribe aria-label="News"
      input type="range" min=0 max=50 step=5 value=level change=slide aria-label="Level"
      select value=size change=fit aria-label="Size":
        option "Small" value="s"
        option "Large" value="l"
      input type="radio" name="size" value="s" checked=(size == "s") input=fit aria-label="Small"
      input type="radio" name="size" checked=(size == "on") change=fit aria-label="Default"
      text log
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let ids = &scene.item(scene.tables().roots[0]).unwrap().children;
    let &[done, news, level, size, small, default, log] = ids.as_slice() else {
        panic!("unexpected controls projection")
    };
    let slide = ControlEdit::Adjust {
        value: 16.,
        commit: true,
    };
    for (node, edit, expected) in [
        (done, ControlEdit::Toggle, "on on none"),
        (news, ControlEdit::Toggle, "weekly off none"),
        (news, ControlEdit::Toggle, " on none"),
        (level, slide, "15 off none"),
    ] {
        assert!(engine.edit_control(node, edit).unwrap());
        present(&mut engine, &mut scene);
        assert_eq!(scene.row::<Text>(log).unwrap().1, expected);
    }
    let large = Choices::read(&scene, size).unwrap().options[1].clone();
    assert!(engine.choose(size, &large).unwrap());
    present(&mut engine, &mut scene);
    assert_eq!(scene.row::<Text>(log).unwrap().1, "l off none");
    for (node, expected) in [(small, "s on none"), (default, "on on none")] {
        assert!(engine.edit_control(node, ControlEdit::Toggle).unwrap());
        present(&mut engine, &mut scene);
        assert_eq!(scene.row::<Text>(log).unwrap().1, expected);
        assert!(!engine.edit_control(node, ControlEdit::Toggle).unwrap());
    }
}

#[test]
fn seeded_forms_keep_boolean_state_and_commit_a_stepped_range_once() {
    use exact_core_engine::forms::{ControlEdit, FormState};
    let plan = contract::compile(include_str!(
        "../../../../host/linux/trials/gtk/controls.contract"
    ))
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let update = |engine: &mut exact_core_engine::CoreEngine, scene: &mut Snapshot| {
        let ack = received(engine, scene);
        assert_eq!(engine.acknowledge(ack), Verdict::Accepted);
    };
    update(&mut engine, &mut scene);
    let ids = &scene.item(scene.tables().roots[0]).unwrap().children;
    let &[_, _, flag, _, include, _, amount, lock, summary, trail, steps] = ids.as_slice() else {
        panic!("unexpected Controls projection")
    };
    assert_eq!(
        engine.form_state(flag),
        Some(FormState::Toggle {
            checked: false,
            mixed: false
        })
    );
    assert_eq!(
        engine.form_state(include),
        Some(FormState::Toggle {
            checked: true,
            mixed: false
        })
    );
    assert_eq!(
        engine.form_state(amount),
        Some(FormState::Range {
            value: 10.,
            min: 5.,
            max: 50.,
            step: Some(5.)
        })
    );
    let toggle = ControlEdit::Toggle;
    assert!(!engine.edit_control(amount, toggle).unwrap());
    assert!(!engine
        .edit_control(
            amount,
            ControlEdit::Adjust {
                value: f64::NAN,
                commit: true
            }
        )
        .unwrap());
    for control in [flag, include] {
        assert!(engine.edit_control(control, toggle).unwrap());
        update(&mut engine, &mut scene);
    }
    assert_eq!(scene.row::<Text>(trail).unwrap().1, "Trail ICS");
    for (value, commit, expected) in [
        (16., false, "Status flagged unread 15"),
        (89., true, "Status flagged unread 50"),
    ] {
        assert!(engine
            .edit_control(amount, ControlEdit::Adjust { value, commit })
            .unwrap());
        update(&mut engine, &mut scene);
        assert_eq!(scene.row::<Text>(summary).unwrap().1, expected);
    }
    assert_eq!(scene.row::<Text>(steps).unwrap().1, "Adjustments 2 / 1");
    // A drag that ends sends only `change`.
    for (value, delivered) in [(f64::NAN, false), (16., true)] {
        let edit = ControlEdit::Commit(value);
        assert_eq!(engine.edit_control(amount, edit).unwrap(), delivered);
    }
    update(&mut engine, &mut scene);
    assert_eq!(
        scene.row::<Text>(summary).unwrap().1,
        "Status flagged unread 15"
    );
    assert_eq!(scene.row::<Text>(steps).unwrap().1, "Adjustments 2 / 2");
    assert_eq!(engine.post(Event::Press { node: lock }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    update(&mut engine, &mut scene);
    assert!(!engine.edit_control(flag, toggle).unwrap());
    assert!(!engine.edit_control(include, toggle).unwrap());
    assert!(!engine
        .edit_control(
            amount,
            ControlEdit::Adjust {
                value: 5.,
                commit: true
            }
        )
        .unwrap());
}

#[test]
fn a_range_delivers_and_shows_a_maximum_on_a_step() {
    use exact_core_engine::forms::{ControlEdit, FormState};
    let plan = contract::compile(
        r#"component App:
  state amount = 1
  action edit(next: number):
    amount = next
  view:
    column:
      input type="range" min=0.8 max=1.4 step=0.05 value=amount input=edit aria-label="Text size"
      text `${amount}`
      input type="range" max="2.999999999999999" value=3 aria-label="Count"
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    let ids = &scene.item(scene.tables().roots[0]).unwrap().children;
    let &[slider, amount, count] = ids.as_slice() else {
        panic!("unexpected range projection")
    };
    assert!(matches!(
        engine.form_state(count),
        Some(FormState::Range { value: 2.0, .. })
    ));
    let edit = ControlEdit::Adjust {
        value: 1.4,
        commit: false,
    };
    assert!(engine.edit_control(slider, edit).unwrap());
    present(&mut engine, &mut scene);
    assert_eq!(scene.row::<Text>(amount).unwrap().1, "1.4");
    assert_eq!(
        engine.form_state(slider),
        Some(FormState::Range {
            value: 1.4,
            min: 0.8,
            max: 1.4,
            step: Some(0.05)
        })
    );
}

#[test]
fn a_range_marks_only_the_suggestions_that_it_can_hold() {
    use exact_core_engine::forms::{options, FormState};
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      input type="range" list="stops" aria-label="Level"
      datalist id="stops" testId="stops":
        option "Loud" value="0.3"
        option "0.1"
        option "0.10"
        option "0.25"
        option "Off" value="0" disabled=true
        option "-0.2"
        option "1.1"
        option "inf"
        option "none"
"#,
    )
    .unwrap();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    received(&mut engine, &mut scene);
    let find = |wanted: &dyn Fn(u32) -> bool| {
        let mut all = scene.all_reading_order().into_iter();
        all.find(|&id| wanted(id)).unwrap()
    };
    let slider = find(&|id| scene.name(id).as_deref() == Some("Level"));
    assert_eq!(engine.suggestion_list(slider).as_deref(), Some("stops"));
    let first = find(&|id| scene.name(id).as_deref() == Some("0.10"));
    let options = options(&scene, scene.parent(first).unwrap()).unwrap();
    assert_eq!(options.len(), 9);
    let marks = |min, max, step| {
        FormState::Range {
            value: 0.,
            min,
            max,
            step,
        }
        .marks(&options)
    };
    assert_eq!(marks(0., 1., Some(0.1)), [0.1, 0.3]);
    assert_eq!(marks(-1., 2., Some(0.05)), [-0.2, 0.1, 0.25, 0.3, 1.1]);
    assert_eq!(marks(0., 1., None), [0.1, 0.25, 0.3]);
    // The steps start at `min`.
    assert_eq!(marks(0.05, 1., Some(0.1)), [0.25]);
}
