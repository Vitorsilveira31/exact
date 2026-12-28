use super::*;

fn uikit_links(column: StyleColumn) -> exact_core_plan::Links {
    let mut links = exact_core_link::dynamic(column);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    links
}

#[test]
fn file_listeners_and_switch_press_need_no_carried_properties() {
    let plan = contract::compile(
        r#"component App:
  state cancelled = false
  action stop:
    cancelled = true
  action failed(message: string):
    cancelled = false
  view:
    column:
      input type="file" cancel=stop aria-label="Import"
      input type="file" error=failed aria-label="Retry"
      input type="checkbox" switch press=stop aria-label="Stop"
      input type="checkbox" switch aria-label="Unbound"
"#,
    )
    .unwrap();
    let column = StyleColumn::Ios;
    let mut links = uikit_links(column);
    links.columns = None;
    let host = HostInputs {
        viewport: exact_engine_api::DEFAULT_VIEWPORT,
        platform: Box::new(FixedMeasure),
        column,
    };
    type Product = CoreEngine<true, true, true, { !exact_core_plan::CARRIED }>;
    let mut engine = Product::product(plan, 1, host, links).unwrap();
    engine.open("/").unwrap();
    let revision = engine.take_revision().unwrap().unwrap();
    let mut scene = Snapshot::default();
    scene.apply(&revision).unwrap();
    let children = &scene.item(scene.roots()[0]).unwrap().children;
    let controls = children.iter().map(|&id| {
        let node = scene.item(id).unwrap().node;
        (
            Kind::of(node.kind).unwrap(),
            scene.row::<exact_scene::FormControl>(id).map(|r| r.0.flags),
        )
    });
    assert_eq!(
        controls.collect::<Vec<_>>(),
        [
            (Kind::File, Some(64)),
            (Kind::File, Some(256)),
            (Kind::Switch, Some(128)),
            (Kind::Switch, None),
        ]
    );
}

#[test]
fn file_picker_cancels_only_on_the_original_mount_and_preserves_selection_order() {
    use exact_engine_api::ShownInputs;
    let plan = contract::compile(r#"component App:
  state log = ""
  state replaced = false
  action cancelled:
    log = log + "cancel "
  action failed(message: string):
    log = log + message + " "
  action preview(files: Picked[]):
    log = log + files.map(f => f.name).join(",")
  action picked(files: Picked[]):
    log = log + " " + files.map(f => f.path + " " + f.type + " " + f.size.toString()).join(",")
    replaced = true
  view:
    column:
      input type="file" multiple change=picked aria-label="Upload" testId="plain"
      if replaced:
        input type="file" cancel=cancelled error=failed aria-label="New draft" testId="replacement"
      else:
        input type="file" accept="image/*" multiple input=preview change=picked cancel=cancelled error=failed aria-label="Choose Photos" testId="files"
      text log testId="log"
"#).unwrap();
    let column = StyleColumn::Ios;
    let host = HostInputs {
        viewport: exact_engine_api::DEFAULT_VIEWPORT,
        platform: Box::new(FixedMeasure),
        column,
    };
    let mut engine = CoreEngine::selected(plan, 1, host, uikit_links(column)).unwrap();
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
    let file = find("files");
    let log = find("log");
    let node = scene.item(file).unwrap().node;

    assert_eq!(node.kind, Kind::File as u32);
    assert_eq!(scene.row::<exact_scene::Text>(file).unwrap().1, "image/*");
    let flags = |id| scene.row::<exact_scene::FormControl>(id).unwrap().0.flags;
    assert_eq!(flags(find("plain")), 32);
    assert_eq!(flags(file), 32 | 64 | 256);
    let target = Target::new(scene.header.revision, file, node.generation);
    let post = |engine: &mut CoreEngine, target: Target, kind, value: &str| {
        let event = Event::Native {
            target,
            kind,
            value: value.into(),
            request: 0,
        };
        assert_eq!(
            engine.post_shown(identity, target.revision, target.generation, event),
            Verdict::Queued
        );
    };
    let other = Target::new(
        scene.header.revision,
        log,
        scene.item(log).unwrap().node.generation,
    );
    post(&mut engine, other, NativeEvent::FileCancel, "");
    assert_eq!(engine.run(), Verdict::Dropped);
    post(&mut engine, target, NativeEvent::FileCancel, "unexpected");
    assert_eq!(engine.run(), Verdict::AppRefused);
    post(&mut engine, target, NativeEvent::FileCancel, "");
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(scene.row::<exact_scene::Text>(log).unwrap().1, "cancel ");
    post(&mut engine, target, NativeEvent::FileError, "private.txt");
    assert_eq!(engine.run(), Verdict::AppRefused);
    post(&mut engine, target, NativeEvent::FileError, "");
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut scene);
    assert_eq!(
        scene.row::<exact_scene::Text>(log).unwrap().1,
        "cancel copy-failed "
    );
    let wire = [
        "app:/tmp/picked/a/0",
        "one.png",
        "image/png",
        "15",
        "app:/tmp/picked/a/1",
        "two.jpg",
        "image/jpeg",
        "24",
    ]
    .join("\0");
    for kind in [NativeEvent::ControlInput, NativeEvent::ControlChange] {
        post(&mut engine, target, kind, &wire);
    }
    for _ in 0..2 {
        assert_eq!(engine.run(), Verdict::Accepted);
        apply_next(&mut engine, &mut scene);
    }
    post(&mut engine, target, NativeEvent::FileCancel, "");
    assert_eq!(engine.run(), Verdict::Dropped);
    post(&mut engine, target, NativeEvent::FileError, "");
    assert_eq!(engine.run(), Verdict::Dropped);
    assert!(engine.take_revision().unwrap().is_none());
    assert_eq!(
        scene.row::<exact_scene::Text>(log).unwrap().1,
        "cancel copy-failed one.png,two.jpg app:/tmp/picked/a/0 image/png 15,app:/tmp/picked/a/1 image/jpeg 24"
    );
}
