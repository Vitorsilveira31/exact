use super::{host, Host, Op};
use exact_engine_api::Engine;

#[test]
fn plain_dialog_header_stays_in_the_sheet_beside_a_projected_route_header() {
    use crate::failure_tests::test_host;
    use exact_scene::{Chrome, Covered, TextStyle};

    let plan = contract::compile(
        r#"routes nav:
  home "/"
component App:
  view:
    main navigationBack="back" width="100%" height="100%":
      column navigationKey="1" navigationBar="auto":
        header testId="bar":
          text "Home" role="heading"
        button "Open" command="show-modal" commandfor="sheet"
        dialog id="sheet" width="100%":
          header testId="header":
            text "Details" role="heading" testId="title"
"#,
    )
    .unwrap();
    let mut inputs = test_host(exact_engine_api::Viewport {
        width: 320.,
        height: 640.,
        font: 16.,
    });
    inputs.column = exact_core_plan::StyleColumn::Ios;
    let mut links = exact_core_link::dynamic(inputs.column);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut h = Host {
        engine: crate::CoreEngine::selected(&plan, 1, inputs, links).unwrap(),
        scene: Default::default(),
        last: None,
    };
    h.engine.open("/").unwrap();
    h.apply(&Op::Present);
    let (bar, header, title) = (h.node("bar"), h.node("header"), h.node("title"));
    let (chrome, name) = h
        .scene
        .all_reading_order()
        .into_iter()
        .find_map(|id| h.scene.row::<Chrome>(id))
        .unwrap();
    assert_eq!(name, "Home");
    assert_eq!(chrome.header, bar);
    assert!(h.scene.row::<Covered>(header).is_none());
    assert_eq!(h.scene.row::<TextStyle>(title).unwrap().0.alignment, 2);
}

#[test]
fn projected_header_keeps_the_authored_weight_and_first_subtitle() {
    let source = r#"routes nav:
  home "/"

component App:
  state phase = 0
  action advance:
    phase = (phase == 2 ? 0 : phase + 1)
  view:
    main navigationBack="back" width="100%" height="100%":
      column navigationKey="1" navigationBar="auto":
        header font-weight=800 text-align="start":
          button press=advance:
            text "Before"
          if phase < 2:
            text "Build" role="heading" aria-level=2 text-align=(phase == 0 ? "start" : "center") font-weight=(phase == 0 ? 500 : 700)
          else:
            text "Build" role="heading" aria-level=2
          button press=advance:
            text "Menu"
          text "State" role="status"
          text "Hidden" display="none"
          if phase < 2:
            column:
              Reserved()
              text "Notice" role="alert"
              Reserved()
              text (phase == 0 ? "Running" : "Ready") href=""
              text "Extra"
        button "Advance" testId="next" press=advance
component Reserved:
  view:
    text "Space" visibility="hidden"
"#;
    let plan = contract::compile(source).unwrap();
    let (mut h, _) = host(&plan);
    for (step, weight, subtitle) in [
        (0, 500, Some("Running")),
        (1, 700, Some("Ready")),
        (2, 0, None),
        (3, 500, Some("Running")),
    ] {
        if step != 0 {
            h.apply(&Op::Press("next"));
            assert!(h.apply(&Op::Take).starts_with("taken"));
            assert!(h.apply(&Op::Present).contains("Accepted"));
        }
        let (chrome, title) = h
            .scene
            .all_reading_order()
            .into_iter()
            .find_map(|id| h.scene.row::<exact_scene::Chrome>(id))
            .expect("header");
        assert_eq!(title, "Build");
        assert_eq!(chrome.title_weight, weight);
        assert_eq!(chrome.title_mode, if step % 3 == 0 { 2 } else { 0 });
        assert_eq!(chrome.subtitle == 0, subtitle.is_none());
        assert_eq!(
            h.scene
                .row::<exact_scene::Text>(chrome.subtitle)
                .map(|(_, value)| value.as_str()),
            subtitle
        );
    }
    assert_eq!(plan.component_uses.len(), 2);
}

#[test]
fn a_linked_row_keeps_its_text_out_of_the_subtitle() {
    for (attr, subtitle) in [
        (r#"href="/""#, "Running"),
        (r#"role="link""#, "Running"),
        (r#"href="""#, "Details"),
    ] {
        let plan = contract::compile(&format!(
            r#"routes nav:
  home "/"
component App:
  view:
    main navigationBack="back" width="100%" height="100%":
      column navigationKey="1" navigationBar="auto":
        header:
          h2 "Build"
          row {attr}:
            text "Space" visibility="hidden"
            text "Details"
          text "Running"
"#
        ))
        .unwrap();
        let (h, _) = host(&plan);
        let (chrome, title) = h
            .scene
            .all_reading_order()
            .into_iter()
            .find_map(|id| h.scene.row::<exact_scene::Chrome>(id))
            .unwrap();
        assert_eq!(title, "Build");
        assert_eq!(
            h.scene.row::<exact_scene::Text>(chrome.subtitle).unwrap().1,
            subtitle,
            "{attr}"
        );
    }
}

#[cfg(exact_scene_admission)]
#[test]
fn metadata_preserves_the_native_header_and_primary_scroll() {
    let source = r#"routes nav:
  home "/"
component App:
  view:
    main navigationBack="back" width="100%" height="100%":
      column navigationKey="1" navigationScroll="rows":
        head title="History"
        head description="Section list"
        header:
          text "Sections" role="heading" aria-level=1
        scroll id="rows" flex=1 min-height=0:
          text "Places"
"#;
    for (before, projects) in [("", true), ("view height=10", false)] {
        let plan = contract::compile(&source.replace(
            "        header:",
            &format!("        {before}\n        header:"),
        ))
        .unwrap();
        let (h, _) = host(&plan);
        let (chrome, title) = h
            .scene
            .all_reading_order()
            .into_iter()
            .find_map(|id| h.scene.row::<exact_scene::Chrome>(id))
            .expect("route");
        assert_ne!(chrome.scroll, 0);
        assert_eq!(chrome.header != 0, projects, "{before}");
        if projects {
            assert_eq!(title, "Sections");
            assert_eq!(chrome.title_mode, 1);
            assert!(h.scene.row::<exact_scene::Covered>(chrome.header).is_some());
        }
    }
}

/// A host that draws no native bar keeps a route's header and the root tablist where they
/// are authored, and a host with a bar has both covered. Built without canvas images, as an
/// app that shows none is. Seed: the tab bar covering the tablist whenever an app shows no
/// images leaves the tablist covered for a host that draws it.
#[test]
fn a_host_that_draws_its_bars_keeps_the_header_and_tablist_uncovered() {
    let source = r#"routes nav:
  tab chats "/"
  tab settings "/settings"
component App:
  action pick(name: string):
    nav = select(nav, name)
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      column flex=1 navigationKey=`${top(nav).id}` navigationBar="auto":
        header testId="header":
          text "Chats" role="heading" aria-level=1
        text "body"
      row role="tablist" testId="tabs" height=56:
        button role="tab" aria-selected=(nav.tab == "chats") press=pick("chats") flex=1:
          image "symbol:home" width=22 height=22
          text "Chats"
        button role="tab" aria-selected=(nav.tab == "settings") press=pick("settings") flex=1:
          image "symbol:gear" width=22 height=22
          text "Settings"
"#;
    let plan = contract::compile(source).unwrap();
    for drawn in [false, true] {
        let mut h = crate::failure_tests::Host::new(&plan);
        h.engine.set_drawn_bars(drawn);
        h.engine.open("/").unwrap();
        h.apply(&Op::Present);
        for name in ["header", "tabs"] {
            let node = h.node(name);
            let covered = h.scene.row::<exact_scene::Covered>(node).is_some();
            assert_eq!(covered, !drawn, "{name} with drawn bars {drawn}");
        }
    }
}

#[test]
fn leading_title_requires_the_heading_to_supply_its_own_alignment() {
    let plan = contract::compile(
        r#"routes nav:
  home "/"
component App:
  state own = false
  action toggle:
    own = !own
  view:
    main:
      column navigationKey="1":
        header text-align="start":
          h2 "Build" text-align=(own ? "start" : none)
        button "Change" press=toggle testId="toggle"
"#,
    )
    .unwrap();
    let (mut h, _) = host(&plan);
    for (step, mode) in [0, 2, 0].into_iter().enumerate() {
        if step > 0 {
            h.apply(&Op::Press("toggle"));
            h.apply(&Op::Take);
            h.apply(&Op::Present);
        }
        let (chrome, _) = h
            .scene
            .all_reading_order()
            .into_iter()
            .find_map(|id| h.scene.row::<exact_scene::Chrome>(id))
            .unwrap();
        assert_eq!(chrome.title_mode, mode, "step {step}");
    }
}

/// The navigation root can carry the key of its top page. It has no bar of its own.
#[test]
fn only_a_page_gives_its_header_and_toolbar_to_a_bar() {
    use exact_scene::{Chrome, ChromeItem, Covered};
    let source = r#"routes nav:
  home "/"
  item "/item"

component App:
  state count = 0
  action add:
    count = count + 1
  action open:
    nav = push(nav, "/item")
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back" width="100%" height="100%":
      header testId="shared":
        h2 `Shared ${count}`
        button "Add" press=add testId="shared-add"
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}`:
          header testId=`page-${e.name}`:
            h2 e.name
            button "Open" press=open testId=`open-${e.name}`
      row role="toolbar" toolbarPlacement="bottom" testId="shared-tools":
        button "Count" press=add testId="shared-count"
"#;
    let plan = contract::compile(source).unwrap();
    let (mut h, _) = host(&plan);
    let check = |h: &mut Host, top: &str| {
        let shared = h.node("shared");
        for id in [shared, h.node("shared-tools")] {
            let covered = h.scene.row::<Covered>(id);
            assert!(
                covered.is_none(),
                "the page draws the shared box over {top}"
            );
        }
        for id in [h.node("shared-add"), h.node("shared-count")] {
            assert!(h.scene.row::<ChromeItem>(id).is_none());
            assert!(
                !h.scene.inert(id),
                "a shared button takes a press over {top}"
            );
        }
        let root = h.scene.parent(shared).unwrap();
        let (bar, _) = h.scene.row::<Chrome>(root).unwrap();
        assert_eq!((bar.bar, bar.header), (2, 0));
        let (page, open) = (
            h.node(&format!("page-{top}")),
            h.node(&format!("open-{top}")),
        );
        assert!(h.scene.row::<Covered>(page).is_some());
        assert!(h.scene.row::<ChromeItem>(open).is_some());
    };
    check(&mut h, "home");
    for (press, top) in [("shared-add", "home"), ("open-home", "item")] {
        h.apply(&Op::Press(press));
        h.apply(&Op::Present);
        check(&mut h, top);
    }
}

/// A Mac window shows this header in its toolbar.
#[test]
fn a_root_without_pages_draws_its_header_on_ios() {
    let source = r#"routes nav:
  home "/"

component App:
  view:
    main navigationKey=`${top(nav).id}` navigationBack="back":
      header testId="header":
        h2 "Only screen"
      text "Body"
"#;
    let (mut h, _) = host(&contract::compile(source).unwrap());
    let header = h.node("header");
    let covered = h.scene.row::<exact_scene::Covered>(header).is_some();
    assert_eq!(covered, cfg!(exact_host_appkit));
}

#[test]
fn every_look_of_the_bar_reaches_the_scene_and_can_change() {
    use exact_scene::Chrome;
    let source = r#"routes nav:
  home "/"

component App:
  state look = "auto"
  action to(value: string):
    look = value
  view:
    main navigationBack="back" width="100%" height="100%":
      column navigationKey="1" navigationBar=look:
        header:
          text "Home" role="heading"
        for word in ["none", "transparent", "clear", "opaque", "auto"] key=word:
          button word press=to(word) testId=word
"#;
    let (mut h, _) = host(&contract::compile(source).unwrap());
    let read = |h: &Host| {
        let ids = h.scene.all_reading_order();
        ids.into_iter()
            .find_map(|id| h.scene.row::<Chrome>(id))
            .map(|(bar, _)| (bar.bar == 2, bar.mode))
            .unwrap()
    };
    let first = read(&h);
    assert_eq!(first.1, 0);
    for (word, mode) in [
        ("none", 1),
        ("transparent", 2),
        ("clear", 3),
        ("opaque", 4),
        ("auto", 0),
    ] {
        h.apply(&Op::Press(word));
        h.apply(&Op::Present);
        assert_eq!(read(&h), (mode == 1 || first.0, mode), "{word}");
    }
}
