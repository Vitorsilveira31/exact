use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

#[cfg(all(exact_native, exact_select_control))]
mod wire;

const SIZES: &str = r#"component App:
  state size = "s"
  state large = "Large"
  state seen = ""
  action preview(next: string):
    size = next
    seen = "input " + next
  action choose(next: string):
    seen = seen + " change " + next
  action rename:
    large = "Huge"
  action lose:
    size = "gone"
  view:
    column:
      select value=size input=preview change=choose aria-label="Size" testId="size":
        option "Small" value="s"
        option large value="l"
        option "None" value=""
        option "Other"
        option "Sold out" value="x" disabled=true
        option "Twice" value="w" disabled=true
        option "Twice" value="w"
        option "Tall" value="t" text-transform="uppercase"
      button "Rename" press=rename testId="rename"
      button "Lose" press=lose testId="lose"
      text seen testId="seen"
"#;

#[cfg(all(exact_native, exact_select_control))]
const DECKS: &str = r#"type Deck = { id: string, name: string }
component App:
  state deck = "it"
  state decks = [Deck(id="ja", name="Japanese"), Deck(id="it", name="Italian"), Deck(id="fr", name="French")]
  state archived = false
  state loaded = some("All decks")
  action rename:
    decks = [Deck(id="fr", name="French"), Deck(id="ja", name="Japanese (3)")]
  action load:
    decks = [Deck(id="it", name="Italian"), Deck(id="fr", name="French")]
    archived = true
    loaded = none
  view:
    column:
      select bind=deck align-self="flex-start" aria-label="Deck" testId="deck":
        for d in decks key=d.id:
          option d.name value=d.id
        if archived:
          option "Old" value="old" disabled=true
        match loaded:
          some(name):
            option name value=""
          none:
            option "Loading" value="..."
      button "Rename" press=rename testId="rename"
      button "Load" press=load testId="load"
      text deck testId="bound"
"#;

fn boot(source: &str) -> Result<Session, String> {
    let plan = contract::compile(source).unwrap();
    Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
}

#[cfg(not(all(exact_native, exact_select_control)))]
#[test]
fn an_unlinked_select_is_refused_before_mount() {
    let error = boot(SIZES).err().expect("unlinked select");
    assert!(error.contains("exact_select_control"), "{error}");
}

#[cfg(all(exact_native, exact_select_control))]
#[test]
fn a_select_carries_its_options_and_accepts_only_one_that_is_still_offered() {
    let mut session = boot(SIZES).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let id = scene.by_test_id("size").unwrap();
    let generation = scene.nodes[&id].generation;
    let row = |title: &str, value: &str, enabled| (title.to_owned(), value.to_owned(), enabled);
    let mut options = vec![
        row("Small", "s", true),
        row("Large", "l", true),
        row("None", "", true),
        row("Other", "Other", true),
        row("Sold out", "x", false),
        row("Twice", "w", false),
        row("Twice", "w", true),
        row("TALL", "t", true),
    ];
    let shown = |scene: &wire::Mirror| {
        let node = &scene.nodes[&id];
        let (chosen, options) = node.choices.clone().unwrap();
        let options = options
            .into_iter()
            .map(|(_, title, value, on)| (title, value, on));
        (node.text.clone(), (chosen, options.collect::<Vec<_>>()))
    };
    let select = &scene.nodes[&id];
    assert_eq!((select.kind, select.label.as_str()), (3, "Size"));
    assert_ne!(select.flags & wire::PRESSABLE, 0);
    assert_eq!(shown(&scene), ("Small".into(), (0, options.clone())));

    let rows: Vec<i64> = select
        .choices
        .iter()
        .flat_map(|c| &c.1)
        .map(|o| o.0)
        .collect();
    let mut now = 0;
    let mut send = |scene: &mut wire::Mirror, target: &str, choice: Option<(i64, &str, &str)>| {
        now += 1;
        let node = scene.by_test_id(target).unwrap();
        let generation = scene.nodes[&node].generation;
        let taken = match choice {
            Some((row, title, value)) => {
                let text = format!("{row}\0{title}\0{value}");
                session.text(scene.revision, node, generation, text, now)
            }
            None => session.press(scene.revision, node, generation, now),
        };
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        taken
    };
    assert!(send(&mut scene, "rename", None));
    options[1] = row("Huge", "l", true);
    assert_eq!(shown(&scene), ("Small".into(), (0, options.clone())));
    for (row, title, value) in [
        (rows[0], "Large", "l"),
        (rows[4], "Sold out", "x"),
        (rows[1], "Medium", "m"),
        (0, "", "l"),
    ] {
        let taken = send(&mut scene, "size", Some((row, title, value)));
        assert!(!taken, "{title}");
    }
    let seen = scene.by_test_id("seen").unwrap();
    assert_eq!(scene.nodes[&seen].text, "");
    for (index, title, value) in [(1, "Huge", "l"), (2, "None", ""), (3, "Other", "Other")] {
        let taken = send(
            &mut scene,
            "size",
            Some((rows[index as usize], title, value)),
        );
        assert!(taken, "{title}");
        assert_eq!(shown(&scene), (title.into(), (index, options.clone())));
        assert_eq!(
            scene.nodes[&seen].text,
            format!("input {value} change {value}")
        );
    }
    assert!(send(&mut scene, "size", Some((rows[7], "TALL", "t"))));
    assert_eq!(shown(&scene), ("TALL".into(), (7, options.clone())));
    assert!(send(&mut scene, "size", Some((rows[6], "Twice", "w"))));
    assert_eq!(scene.nodes[&seen].text, "input w change w");
    assert!(send(&mut scene, "lose", None));
    assert_eq!(shown(&scene), (String::new(), (-1, options.clone())));
    let small = format!("{}\0Small\0s", rows[0]);
    assert!(!session.text(scene.revision, id, generation + 1, small, 100));
}

#[cfg(all(exact_native, exact_select_control))]
#[test]
fn a_menu_opened_before_its_options_changed_chooses_only_what_it_showed() {
    // What each choice from the first menu does after a button changes the options.
    for (change, title, value, bound) in [
        ("rename", "Japanese", "ja", Some("ja")),
        ("rename", "French", "fr", Some("fr")),
        ("rename", "Italian", "it", None),
        ("load", "French", "fr", Some("fr")),
        ("load", "Japanese", "ja", None),
        ("load", "All decks", "", None),
    ] {
        let mut session = boot(DECKS).unwrap();
        let mut scene = wire::Mirror::default();
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let id = scene.by_test_id("deck").unwrap();
        let (revision, generation) = (scene.revision, scene.nodes[&id].generation);
        let (chosen, menu) = scene.nodes[&id].choices.clone().unwrap();
        assert_eq!((chosen, menu.len()), (1, 4));
        assert_eq!(scene.nodes[&id].text, "Italian");

        let button = scene.by_test_id(change).unwrap();
        assert!(session.press(revision, button, scene.nodes[&button].generation, 1));
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let (chosen, now) = scene.nodes[&id].choices.clone().unwrap();
        let titles: Vec<_> = now.iter().map(|o| (o.1.as_str(), o.3)).collect();
        if change == "rename" {
            let expected = [
                ("French", true),
                ("Japanese (3)", true),
                ("All decks", true),
            ];
            assert_eq!(titles, expected);
            // No option has the bound value now.
            assert_eq!((chosen, scene.nodes[&id].text.as_str()), (-1, ""));
        } else {
            let expected = [
                ("Italian", true),
                ("French", true),
                ("Old", false),
                ("Loading", true),
            ];
            assert_eq!(titles, expected);
            assert_eq!((chosen, scene.nodes[&id].text.as_str()), (0, "Italian"));
        }

        let row = menu.iter().find(|o| o.1 == title).unwrap().0;
        let pick = format!("{row}\0{title}\0{value}");
        let taken = session.text(revision, id, generation, pick, 2);
        assert_eq!(taken, bound.is_some(), "{change}, {title}");
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let label = scene.by_test_id("bound").unwrap();
        assert_eq!(
            scene.nodes[&label].text,
            bound.unwrap_or("it"),
            "{change}, {title}"
        );
    }
}

/// An option whose value is its place in the list does not pass the choice on to its successor.
#[cfg(all(exact_native, exact_select_control))]
#[test]
fn a_reused_value_does_not_choose_another_option() {
    let source = r#"component App:
  state at = 9
  state names = ["Ada", "Ben"]
  action choose(value: string):
    at = value == "0" ? 0 : 1
  action drop:
    names = ["Ben"]
  view:
    column:
      select value=`${at}` change=choose aria-label="Name" testId="name":
        for n, i in names key=n:
          option n value=`${i}`
      button "Drop" press=drop testId="drop"
"#;
    for (title, taken) in [("Ada", false), ("Ben", true)] {
        let mut session = boot(source).unwrap();
        let mut scene = wire::Mirror::default();
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let id = scene.by_test_id("name").unwrap();
        let menu = scene.nodes[&id].choices.clone().unwrap().1;
        let (row, _, value, _) = menu.into_iter().find(|o| o.1 == title).unwrap();
        let drop = scene.by_test_id("drop").unwrap();
        assert!(session.press(scene.revision, drop, scene.nodes[&drop].generation, 1));
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let pick = format!("{row}\0{title}\0{value}");
        let generation = scene.nodes[&id].generation;
        assert_eq!(
            session.text(scene.revision, id, generation, pick, 2),
            taken,
            "{title}"
        );
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        assert_eq!(scene.nodes[&id].text, if taken { "Ben" } else { "" });
    }
}

#[cfg(all(exact_native, exact_select_control))]
#[test]
fn a_choice_opens_a_window_without_another_input() {
    let source = r##"routes nav:
  home "/" Home
  notfound Missing

component App:
  view:
    main:
      outlet

component Missing:
  view:
    text "Missing"

component Home:
  action go(next: string):
    openWindow("/")
  view:
    select change=go aria-label="Go" testId="go":
      option "Next" value="n"
"##;
    let mut session = boot(source).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let go = scene.by_test_id("go").unwrap();
    let generation = scene.nodes[&go].generation;
    let row = scene.nodes[&go].choices.as_ref().unwrap().1[0].0;
    assert!(session.text(scene.revision, go, generation, format!("{row}\0Next\0n"), 1));
    assert_eq!(session.take_window_intents().len(), 1);
}

#[cfg(all(exact_native, exact_select_control))]
#[test]
fn a_menu_lists_headings_that_nobody_can_choose() {
    let source = r#"component App:
  state kind = "basic"
  state heading = "Suggested"
  state offline = false
  action leave:
    heading = "Offline"
    offline = true
  view:
    column:
      select bind=kind aria-label="Type" testId="type":
        optgroup label="Installed":
          option "Basic" value="basic"
        optgroup label=heading disabled=offline:
          option value="listening":
            text "Listening"
            text "Audio on front"
        option "None" value=""
      button "Leave" press=leave testId="leave"
      text kind testId="bound"
"#;
    let mut session = boot(source).unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let id = scene.by_test_id("type").unwrap();
    let rows = |scene: &wire::Mirror| {
        let (chosen, rows) = scene.nodes[&id].choices.clone().unwrap();
        let shown = rows.iter().map(|o| (o.0.min(0), o.1.clone(), o.3));
        (chosen, shown.collect::<Vec<_>>(), rows)
    };
    let expected = |label: &str, on| {
        [
            (-1, "Installed", false),
            (0, "Basic", true),
            (-1, label, false),
            (0, "Listening\t\nAudio on front", on),
            (-2, "", false),
            (0, "None", true),
        ]
        .map(|(row, title, on)| (row, title.to_owned(), on))
    };
    let (chosen, shown, menu) = rows(&scene);
    assert_eq!((chosen, &shown[..]), (1, &expected("Suggested", true)[..]));

    let mut pick = |scene: &mut wire::Mirror, at: usize| {
        let (row, title, value, _) = &menu[at];
        let text = format!("{row}\0{title}\0{value}");
        let taken = session.text(scene.revision, id, scene.nodes[&id].generation, text, 1);
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        let bound = scene.by_test_id("bound").unwrap();
        (taken, scene.nodes[&bound].text.clone())
    };
    assert_eq!(pick(&mut scene, 2), (false, "basic".into()), "a heading");
    assert_eq!(
        pick(&mut scene, 4),
        (false, "basic".into()),
        "a group's end"
    );
    assert_eq!(pick(&mut scene, 3), (true, "listening".into()));
    assert_eq!(scene.nodes[&id].text, "Listening", "the closed control");
    assert_eq!(rows(&scene).0, 3);

    // A change to a group renews the menu of its select.
    let leave = scene.by_test_id("leave").unwrap();
    assert!(session.press(scene.revision, leave, scene.nodes[&leave].generation, 2));
    while let Some(delta) = session.take_and_acknowledge_delta() {
        scene.apply(&delta);
    }
    assert_eq!(rows(&scene).1, expected("Offline", false));
}
