use super::*;

/// The canvas reads the value of an own spinbutton from its text, and the range from both bounds.
#[cfg(all(exact_native, exact_own_spinbutton))]
#[test]
fn a_spinbutton_hears_the_arrow_keys_and_publishes_its_value() {
    let plan = compile_plan(
        r#"component App:
  state boxes = 2
  action adjust(key: string):
    boxes = key == "ArrowUp" ? boxes + 1 : boxes - 1
  view:
    column role="spinbutton" tabindex=0 keydown=adjust disabled=(boxes == 4) aria-label="Boxes" aria-valuenow=boxes aria-valuemin=0 aria-valuemax=(boxes == 4 ? "" : "9") aria-valuetext=(boxes == 2 ? "2 boxes" : "") testId="boxes":
      text `${boxes}`
"#,
    );
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut session =
        Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let id = mirror.by_test_id("boxes").unwrap();
    let mut key = |mirror: &mut wire::Mirror, key: &str, time| {
        let generation = mirror.nodes[&id].generation;
        let value = format!("{key}\n{key}\nfalse\nfalse");
        let kind = exact_scene::NativeEvent::Key as u32;
        let heard = session.native_event(mirror.revision, id, generation, kind, value, time);
        if heard {
            mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        }
        heard
    };
    let read = |mirror: &wire::Mirror| {
        let node = &mirror.nodes[&id];
        let keyed = flag::FIELDKEY | flag::FOCUSABLE;
        let ranged = node.flags & exact_android::FLAG_AX_VALUED != 0;
        assert_eq!((node.kind, node.flags & keyed), (0, keyed));
        (
            node.text.clone(),
            ranged.then_some(node.ax_value),
            node.flags & flag::DISABLED != 0,
        )
    };
    assert_eq!(read(&mirror), ("2 boxes".into(), Some(222_222), false));
    assert!(key(&mut mirror, "ArrowUp", 1));
    assert_eq!(read(&mirror), ("3".into(), Some(333_333), false));
    assert!(key(&mut mirror, "ArrowUp", 2));
    assert_eq!(read(&mirror), ("4".into(), None, true));
    assert!(!key(&mut mirror, "ArrowDown", 3));
}

#[cfg(all(exact_advisory, exact_access_options))]
#[test]
fn the_texts_that_describe_a_control_reach_the_presenter() {
    let path = std::path::Path::new("described.contract");
    let source = r#"component App:
  state note = "Sent daily"
  state by = "Free"
  state agreed = false
  action agree(checked):
    agreed = checked
  action edit:
    note = "Sent weekly"
  action clear:
    note = ""
    by = ""
  view:
    column:
      button "Subscribe" press=edit aria-describedby="price note" -exact-accessibility-value="Off" testId="button"
      input value="" placeholder="Name" aria-label="Your name" aria-describedby="note" testId="field"
      input type="checkbox" checked=agreed change=agree aria-label="Agree" aria-describedby="note" testId="box"
      button "Clear" press=clear title="A tip" testId="clear"
      text note id="note"
      text by id="price"
"#;
    let mut compiler = contract::CompileSession::new();
    compiler.set_contract_overlay(path, source.to_owned());
    let plan = match compiler.check_target(path, Some("android"), &mut Default::default()) {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan.encode(),
        Ok(_) => panic!("The page is no app"),
        Err(problem) => panic!("Android refuses the page: {problem:?}"),
    };
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut session =
        Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let ids = ["button", "field", "box", "clear"].map(|name| mirror.by_test_id(name).unwrap());
    for (time, (press, words)) in [
        (None, ["Free Sent daily", "Sent daily", "Sent daily", ""]),
        (
            Some(ids[0]),
            ["Free Sent weekly", "Sent weekly", "Sent weekly", ""],
        ),
        (Some(ids[3]), [""; 4]),
    ]
    .into_iter()
    .enumerate()
    {
        if let Some(id) = press {
            let generation = mirror.nodes[&id].generation;
            assert!(session.press(mirror.revision, id, generation, time as u64));
            mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        }
        let said = ids.map(|id| mirror.nodes[&id].description.as_str());
        assert_eq!(said, words);
        assert_eq!(mirror.nodes[&ids[0]].placeholder, "\u{1}Off");
        assert_eq!(mirror.nodes[&ids[1]].placeholder, "Name");
        assert_eq!(mirror.nodes[&ids[1]].label, "Your name");
    }
}

#[cfg(exact_access_options)]
#[test]
fn the_value_of_a_button_reaches_the_presenter() {
    let plan = compile_plan(
        r#"component App:
  state reading = "せい"
  action edit:
    reading = reading == "せい" ? "なま" : ""
  view:
    column:
      button reading press=edit title="A tip" aria-label="Edit reading for 生" -exact-accessibility-value=reading testId="edit"
      button "Next" press=edit title="Another tip" testId="next"
      input value="" placeholder="A reading" aria-label="Search" testId="search"
"#,
    );
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut session =
        Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let ids = ["edit", "next", "search"].map(|name| mirror.by_test_id(name).unwrap());
    for (time, value) in ["\u{1}せい", "\u{1}なま", ""].into_iter().enumerate() {
        let texts = ids.map(|id| mirror.nodes[&id].placeholder.as_str());
        assert_eq!(texts, [value, "", "A reading"]);
        assert_eq!(mirror.nodes[&ids[0]].label, "Edit reading for 生");
        if !value.is_empty() {
            let generation = mirror.nodes[&ids[0]].generation;
            assert!(session.press(mirror.revision, ids[0], generation, time as u64 + 1));
            let delta = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
            assert!(!delta.whole);
        }
    }
}

#[cfg(exact_access_sets)]
#[test]
fn a_table_without_numbers_reaches_the_presenter_with_its_roles() {
    let plan = compile_plan(
        r#"component App:
  view:
    main:
      table testId="table":
        tr testId="row":
          th testId="header":
            text "Day"
          td testId="cell":
            text "4"
      column role="table" testId="own":
        row role="row" testId="own-row":
          text "4" role="cell" testId="own-cell"
"#,
    );
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let mut session =
        Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    use exact_scene::Role;
    for (name, role) in [
        ("table", Role::Table),
        ("row", Role::Row),
        ("header", Role::Columnheader),
        ("cell", Role::Cell),
        ("own", Role::Table),
        ("own-row", Role::Row),
        ("own-cell", Role::Cell),
    ] {
        let node = &mirror.nodes[&mirror.by_test_id(name).unwrap()];
        assert_eq!(u32::from(node.role), role as u32, "{name}");
        assert_eq!(node.set, None, "{name}");
    }
}
