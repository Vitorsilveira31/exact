use super::*;

#[test]
fn local_card_drop_reads_live_membership_and_window_point() {
    let source = r#"
component App:
  state members: string[] = ["old", "a\nb", "É"]
  state received = ""
  action add(c: string, e: DragEvent):
    members = members.concat(e.items.map((it) => it.data))
    received = `${c}/${e.items.map((it) => it.type).join("")}/${e.items.map((it) => it.data).join("")}/${e.clientX}/${e.offsetY}`
  view:
    column:
      view dropAccept="x-exact/landmark" dropReject=members drop=add("places") testId="tile":
        text "Places"
      text `${received}/${members.length}` testId="result"
"#;
    let _plan = contract::compile(source).unwrap();
    for leaf in ["input", "text"] {
        let bad = source
            .replace("view dropAccept", &format!("{leaf} dropAccept"))
            .replace(":\n        text \"Places\"", "");
        let error = contract::compile(&bad).err().unwrap();
        assert_eq!(error.id, "lower-attr-tag", "{error:?}");
        assert!(error.message.contains("dropAccept"), "{error:?}");
    }
    for bad in [
        source.replace("dropReject=members", "dropReject=true"),
        source.replace("dropAccept=\"x-exact/landmark\"", ""),
        source.replace("x-exact/landmark", "text/plain"),
        source.replace("drop=add(\"places\")", ""),
    ] {
        assert!(contract::compile(&bad).is_err(), "{bad}");
    }
    #[cfg(exact_native)]
    {
        let (mut h, _) = host(&_plan);
        let id = h.node("tile");
        let (row, policy) = h.scene.row::<exact_scene::DropTarget>(id).unwrap();
        assert_eq!(&policy[..row.type_end as usize], "x-exact/landmark");
        assert!(policy.ends_with("old\na%0Ab\n%C3%89\n"), "{policy:?}");
        let revision = h.scene.header.revision;
        let generation = h.scene.item(id).unwrap().node.generation;
        let post = |kind: &str, x: &str, data: &str, generation| Event::Shown {
            revision,
            generation,
            input: Box::new(Event::Native {
                target: exact_scene::Target::new(revision, id, generation),
                kind: exact_scene::NativeEvent::LocalDrop,
                request: 0,
                value: format!("{kind}\n{x}\n74\n8\n12.5\n{data}"),
            }),
        };
        let t = "x-exact/landmark";
        assert!(h
            .engine
            .admit_shown_input(post(t, "9", "stale", generation + 1), true)
            .is_err());
        for (kind, x, data) in [
            ("x-exact/place", "9", "wrong"),
            (t, "NaN", "bad"),
            (t, "9", "old"),
            (t, "9", "a\nb"),
            (t, "9", "É"),
            (t, "17.25", "山\n42"),
            (t, "21", "山\n42"),
        ] {
            let event = h
                .engine
                .admit_shown_input(post(kind, x, data, generation), true)
                .unwrap();
            assert_eq!(h.engine.post(event), Verdict::Queued);
            h.engine.run();
        }
        h.apply(&Op::Present);
        let result = h.node("result");
        assert_eq!(
            h.scene.row::<exact_scene::Text>(result).unwrap().1,
            "places/x-exact/landmark/山\n42/17.25/12.5/4"
        );
    }
}

#[test]
fn local_preview_reaims_without_reading_or_inserting_the_item() {
    let source = r#"
component App:
  state trace = ""
  state blocked = false
  action disable:
    blocked = true
  state members: string[] = []
  action hover(name: string):
    trace = trace + name
  action unhover:
    trace = trace + "-"
  action step(s: string, e: DragEvent):
    trace = trace + s + `${e.clientX}/${e.offsetY}/${e.items.length};`
  action commit(e: DragEvent):
    members = members.concat(e.items.map((it) => it.data))
  view:
    column:
      button press=disable testId="disable":
        text "Disable"
      view disabled=blocked dropAccept="x-exact/landmark" dropReject=members drop=commit dragenter=step("E") dragover=step("O") dragleave=step("L") testId="tile":
        view dragenter=hover("+") dragover=step("C") dragleave=unhover testId="card":
          text "Here"
      text `${trace}${members.join(",")}` testId="result"
"#;
    let _plan = contract::compile(source).unwrap();
    #[cfg(exact_native)]
    {
        use exact_scene::NativeEvent::*;
        let (mut h, _) = host(&_plan);
        let tile = h.node("tile");
        let card = h.node("card");
        let event = |h: &Host, id, kind, x| {
            let revision = h.scene.header.revision;
            let generation = h.scene.item(id).unwrap().node.generation;
            Event::Shown {
                revision,
                generation,
                input: Box::new(Event::Native {
                    target: exact_scene::Target::new(revision, id, generation),
                    kind,
                    request: 0,
                    value: format!("x-exact/landmark\n{x}\n90\n1\n4\n42"),
                }),
            }
        };
        for (id, kind, x) in [
            (tile, LocalEnter, 20),
            (tile, LocalOver, 23),
            (card, LocalEnter, 24),
            (card, LocalOver, 24),
            (card, LocalLeave, 25),
            (tile, LocalLeave, 26),
            (tile, LocalEnter, 27),
            (tile, LocalDrop, 29),
            (tile, LocalOver, 30),
            (tile, LocalDropPreviewed, 30),
            (tile, LocalDrop, 31),
        ] {
            let event = event(&h, id, kind, x);
            let input = h.engine.admit_shown_input(event, true).unwrap();
            assert_eq!(h.engine.post(input), Verdict::Queued);
        }
        while h.engine.run() != Verdict::Idle {}
        h.apply(&Op::Present);
        let result = h.node("result");
        assert_eq!(
            h.scene.row::<exact_scene::Text>(result).unwrap().1,
            "E20/4/0;O23/4/0;+C24/4/0;-L26/4/0;E27/4/0;L30/4/0;42"
        );

        let (mut h, _) = host(&_plan);
        let tile = h.node("tile");
        let enter = event(&h, tile, LocalEnter, 40);
        let release = event(&h, tile, LocalDropPreviewed, 41);
        let input = h.engine.admit_shown_input(enter, true).unwrap();
        assert_eq!(h.engine.post(input), Verdict::Queued);
        while h.engine.run() != Verdict::Idle {}
        h.apply(&Op::Press("disable"));
        h.apply(&Op::Present);
        let input = h.engine.admit_shown_input(release, true).unwrap();
        assert!(matches!(
            input,
            Event::Native {
                kind: LocalLeave,
                ..
            }
        ));
        assert_eq!(h.engine.post(input), Verdict::Queued);
        while h.engine.run() != Verdict::Idle {}
        h.apply(&Op::Present);
        let result = h.node("result");
        assert_eq!(
            h.scene.row::<exact_scene::Text>(result).unwrap().1,
            "E40/4/0;L41/4/0;"
        );
    }
}

#[cfg(all(exact_native, exact_mac_file_drops))]
#[test]
fn finder_drop_only_releases_the_ordered_files_on_drop() {
    use exact_scene::NativeEvent::{FileError, LocalDrop, LocalOver};
    let plan = contract::compile(
        r#"
component App:
  state value = "unset"
  action show(deck: string, e: DragEvent):
    value = `${deck}/${e.types.join(",")}/${e.items.length}/${e.files.map(f => `${f.path} ${f.name} ${f.type} ${f.size}`).join(",")}`
  action failed(reason: string):
    value = reason
  view:
    column:
      for deck in ["A", "B"] key=deck:
        view dropAccept="text/csv,.csv" dragover=show(deck) drop=show(deck) error=failed testId=deck:
          text deck
      text value testId="result"
"#,
    )
    .unwrap();
    let (mut h, _) = host(&plan);
    let id = h.node("A");
    let base = "app:/tmp/picked/E014B666-0855-4023-9630-B8FA385F08D2";
    let paths = format!("{base}/0\0a\nb.csv\0text/csv\x001\0{base}/1\0b.csv\0text/csv\x002");
    for (kind, data, expected) in [
        (FileError, "", "copy-failed"),
        (LocalOver, "", "A/Files/0/"),
        (LocalDrop, "/outside\0file\0text/plain\x001", "A/Files/0/"),
        (
            LocalDrop,
            "app:/tmp/picked/../0\0file\0text/plain\x001",
            "A/Files/0/",
        ),
        (
            LocalDrop,
            &format!("{base}/0\0file\0text/plain\x009007199254740992"),
            "A/Files/0/",
        ),
        (
            LocalDrop,
            paths.as_str(),
            &format!("A/Files/0/{base}/0 a\nb.csv text/csv 1,{base}/1 b.csv text/csv 2"),
        ),
    ] {
        let revision = h.scene.header.revision;
        let generation = h.scene.item(id).unwrap().node.generation;
        let event = Event::Shown {
            revision,
            generation,
            input: Box::new(Event::Native {
                target: exact_scene::Target::new(revision, id, generation),
                kind,
                request: 0,
                value: if kind == FileError {
                    String::new()
                } else {
                    format!("Files\n20\n40\n1\n2\n{data}")
                },
            }),
        };
        let event = h.engine.admit_shown_input(event, true).unwrap();
        assert_eq!(h.engine.post(event), Verdict::Queued);
        h.engine.run();
        h.apply(&Op::Present);
        let result = h.node("result");
        assert_eq!(
            h.scene.row::<exact_scene::Text>(result).unwrap().1,
            expected
        );
    }
}

/// The native bar covers the button of a tab, which still hears that its files failed to copy.
#[cfg(all(exact_native, exact_mac_file_drops))]
#[test]
fn a_tab_under_the_native_bar_hears_a_failed_copy() {
    let plan = contract::compile(
        r#"routes nav:
  tab library "/"
  tab review "/review"
component App:
  state log = "start"
  action pick(name: string):
    nav = select(nav, name)
  action receive(e: DragEvent):
    log = "drop"
  action failed(reason: string):
    log = reason
  view:
    main height="100%" navigationKey=`${top(nav).id}`:
      column flex=1 navigationKey=`${top(nav).id}`:
        text log testId="log"
      row role="tablist" toolbarPlacement="sidebar-adaptable":
        button role="tab" aria-selected=(nav.tab == "library") press=pick("library") dropAccept="text/csv,.csv" drop=receive error=failed testId="library":
          image "symbol:book"
          text "Library"
        button role="tab" aria-selected=(nav.tab == "review") press=pick("review"):
          image "symbol:star"
          text "Review"
"#,
    )
    .unwrap();
    let mut h = Host::new(&plan);
    h.apply(&Op::Open("/"));
    h.apply(&Op::Present);
    let tab = h.node("library");
    assert!(h.scene.inert(tab), "the bar covers its button");
    let revision = h.scene.header.revision;
    let generation = h.scene.item(tab).unwrap().node.generation;
    let event = Event::Shown {
        revision,
        generation,
        input: Box::new(Event::Native {
            target: exact_scene::Target::new(revision, tab, generation),
            kind: exact_scene::NativeEvent::FileError,
            request: 0,
            value: String::new(),
        }),
    };
    let event = h.engine.admit_shown_input(event, true).unwrap();
    assert_eq!(h.engine.post(event), Verdict::Queued);
    h.engine.run();
    h.apply(&Op::Present);
    let log = h.node("log");
    assert_eq!(
        h.scene.row::<exact_scene::Text>(log).unwrap().1,
        "copy-failed"
    );
}

#[cfg(all(exact_native, not(any(exact_host_appkit, exact_android_canvas))))]
#[test]
fn bare_drop_receives_the_actual_local_type_but_never_files() {
    let plan = contract::compile(
        r#"component App:
  state result = ""
  action take(label: string, e: DragEvent):
    result = result + label + e.types.join(",")
  view:
    column:
      row drop=take("/") testId="target":
        text "Drop here"
      text result testId="result"
"#,
    )
    .unwrap();
    let (mut h, _) = host(&plan);
    let id = h.node("target");
    let (row, policy) = h.scene.row::<exact_scene::DropTarget>(id).unwrap();
    let accepted = &policy[..row.type_end as usize];
    assert_eq!(accepted, "x-exact/*");
    assert!(!exact_core_plan::file_drop_filter(accepted));
    let revision = h.scene.header.revision;
    let generation = h.scene.item(id).unwrap().node.generation;
    for kind in ["x-exact/card", "Files", "text/plain", "x-exact/tab"] {
        let event = Event::Shown {
            revision,
            generation,
            input: Box::new(Event::Native {
                target: exact_scene::Target::new(revision, id, generation),
                kind: exact_scene::NativeEvent::LocalDrop,
                request: 0,
                value: format!("{kind}\n9\n74\n8\n12\n42"),
            }),
        };
        let event = h.engine.admit_shown_input(event, true).unwrap();
        assert_eq!(h.engine.post(event), Verdict::Queued);
    }
    while h.engine.run() != Verdict::Idle {}
    h.apply(&Op::Present);
    let result = h.node("result");
    assert_eq!(
        h.scene.row::<exact_scene::Text>(result).unwrap().1,
        "/x-exact/card/x-exact/tab"
    );
}
