//! The page as a screen reader gets it (LLP 1271.006).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{
    tree::{Action, Element, Kind, Tree, Watch},
    Display, Input,
};
use exact_windows_app::Standard;
use support::*;

const PAGE: &str = r##"component App:
  state n = 0
  state name = "Ada"
  state gone = false
  action more:
    n = n + 1
  action edit(v: string):
    name = v
  action remove:
    gone = true
  view:
    scroll height=300 gap=8 align-items="start":
      h1 "People"
      text `Count ${n}` testId="count"
      button press=more testId="more" aria-describedby="how rule absent":
        text "Add"
        text "one"
      button press=more disabled=true testId="off":
        text "Off"
      text "Not a rule" id="rule" display="none"
      text `After ${n}` id="how"
      a href="/about" testId="about":
        text "About"
      input value=name input=edit aria-label="Name" testId="name"
      input value="Fixed" readonly=true aria-label="Code" testId="code"
      input type="password" aria-label="Secret" testId="secret"
      if !gone:
        button press=remove testId="remove":
          text "Remove"
      text "Decoration" aria-hidden=true
      ul:
        for i in range(30) key=i:
          li:
            text `Row ${i}`
            text "Moved" display="none"
            text "Mark" aria-hidden=true
            text:
              text "Old" display="none"
      button command="show-modal" commandfor="ask" testId="open":
        text "Ask"
      column inert=true:
        dialog id="ask" aria-label="Sure?":
          button command="close" commandfor="ask" testId="yes":
            text "Yes"
"##;

fn read(display: &mut Display<Standard>) -> Watch {
    let watch = display.targets().watch();
    assert!(watch.tree().items.is_empty());
    send(display, Input::Expose);
    watch
}

fn named<'a>(tree: &'a Tree, name: &str) -> &'a Element {
    let mut all = tree.items.iter().filter(|e| e.name == name);
    let found = all
        .next()
        .unwrap_or_else(|| panic!("no {name}: {:?}", outline(tree)));
    assert!(all.next().is_none(), "two of {name}");
    found
}

fn outline(tree: &Tree) -> Vec<(Kind, &str)> {
    let all = tree.items.iter();
    all.map(|e| (e.kind, e.name.as_str())).collect()
}

fn act(display: &mut Display<Standard>, watch: &Watch, name: &str, action: Action) {
    let id = named(&watch.tree(), name).id;
    let message = display.targets().act(id, action);
    display.deliver(message, |frame, _| Ok(frame)).unwrap();
}

#[test]
fn seeded_the_tree_names_what_the_frame_shows_and_nothing_else() {
    let mut display = open(PAGE);
    let watch = read(&mut display);
    let tree = watch.tree();
    let field = Kind::Field { secure: false };
    let secret = Kind::Field { secure: true };
    let outline = outline(&tree);
    let start = [
        (Kind::Heading(1), "People"),
        (Kind::Text, "Count 0"),
        (Kind::Button, "Add one"),
        (Kind::Button, "Off"),
        (Kind::Text, "After 0"),
        (Kind::Link, "About"),
        (field, "Name"),
        (field, "Code"),
        (secret, "Secret"),
        (Kind::Button, "Remove"),
        (Kind::List, ""),
        (Kind::Row, "Row 0"),
        (Kind::Text, "Row 0"),
    ];
    let page = outline.iter().position(|e| *e == start[0]).unwrap();
    assert_eq!(&outline[page..page + start.len()], &start, "{outline:?}");
    assert_eq!(outline.last(), Some(&(Kind::Button, "Ask")));
    let hidden = ["Decoration", "Moved", "Mark", "Old"];
    assert!(!outline.iter().any(|(_, name)| hidden.contains(name)));

    assert_eq!(named(&tree, "Name").value.as_deref(), Some("Ada"));
    assert_eq!(named(&tree, "Secret").value, None);
    let more = |tree: &Tree| named(tree, "Add one").description.clone();
    assert_eq!(more(&tree), "After 0 Not a rule");
    act(&mut display, &watch, "Add one", Action::Press);
    assert_eq!(more(&watch.tree()), "After 1 Not a rule");
    assert!(!named(&tree, "Off").enabled && !named(&tree, "Off").focusable);
    for (name, id) in [("Add one", "more"), ("Name", "name")] {
        let at = named(&tree, name).bounds;
        assert_eq!([at.x, at.y, at.w, at.h], bounds(&display, id), "{name}");
    }
    // A row below the window stays in the list, with nothing to see.
    let row = tree.items.iter().rfind(|e| e.kind == Kind::Row).unwrap();
    assert!(row.bounds.is_empty());
    let list = &tree.items[row.parent.unwrap() as usize];
    assert_eq!((list.kind, list.children.len()), (Kind::List, 30));
}

#[test]
fn seeded_the_tree_follows_the_selected_tab() {
    let source = r#"routes nav:
  tab people "/"
  tab places "/places"
component App:
  action pick(name: string):
    nav = select(nav, name)
  view:
    main navigationKey=`${top(nav).id}` position="absolute" inset=0 display="flex" flex-direction="column":
      row role="tablist" aria-label="Sections":
        for tab in nav.tabs key=tab.name:
          button tab.name role="tab" aria-controls=`panel-${tab.name}` aria-selected=(nav.tab == tab.name) press=pick(tab.name) testId=`tab-${tab.name}`
      column position="relative" flex=1:
        for tab in nav.tabs key=tab.name:
          column role="tabpanel" id=`panel-${tab.name}` position="absolute" inset=0:
            for entry in tab.stack key=entry.id:
              column navigationKey=`${entry.id}` position="absolute" inset=0:
                h1 `About ${entry.name}`
"#;
    let mut display = open(source);
    let watch = read(&mut display);
    let headings = |tree: &Tree| -> Vec<String> {
        let all = tree.items.iter();
        let headings = all.filter(|e| matches!(e.kind, Kind::Heading(_)));
        headings.map(|e| e.name.clone()).collect()
    };
    assert_eq!(headings(&watch.tree()), ["About people"]);
    click(&mut display, "tab-places");
    assert_eq!(headings(&watch.tree()), ["About places"]);
}

#[test]
fn seeded_scroll_uses_the_inner_pane_even_when_partly_clipped() {
    use exact_windows::tree::Movement::{Line, Percent};
    let mut display = open(
        r#"component App:
  view:
    scroll aria-label="Outer" width=250 height=100:
      column width=250 height=300 flex-shrink=0:
        box height=50
        scroll aria-label="Inner" width=200 height=100 flex-shrink=0:
          box width=200 height=400 flex-shrink=0
"#,
    );
    let watch = read(&mut display);
    let axis = |name| named(&watch.tree(), name).scroll.unwrap()[1];
    assert_eq!(axis("Inner").view, 25.);
    let scroll = |display: &mut Display<Standard>, by| {
        act(display, &watch, "Inner", Action::Scroll([None, Some(by)]));
    };
    scroll(&mut display, Percent(50.));
    assert_eq!(axis("Inner").position, Some(50.));
    scroll(&mut display, Line(1.));
    let first = axis("Inner").position.unwrap();
    assert!(first > 50.);
    scroll(&mut display, Line(-1.));
    assert_eq!(axis("Inner").position, Some(50.));
    scroll(&mut display, Percent(100.));
    scroll(&mut display, Line(1.));
    assert_eq!(axis("Inner").position, Some(100.));
    assert_eq!(axis("Outer").position, Some(0.));
}

#[test]
fn seeded_a_percentage_rests_on_the_nearest_stop() {
    use exact_windows::tree::Movement::Percent;
    let mut display = open(
        r#"component App:
  view:
    column align-items="start":
      scroll aria-label="Days" width=100 height=40 overflow="scroll" scroll-snap-type="x mandatory":
        row:
          for day in range(3) key=day:
            box width=100 height=40 flex-shrink=0 scroll-snap-align="start"
"#,
    );
    let watch = read(&mut display);
    for (asked, shown) in [(40., 50.), (90., 100.), (20., 0.)] {
        let to = Action::Scroll([Some(Percent(asked)), None]);
        act(&mut display, &watch, "Days", to);
        let [across, _] = named(&watch.tree(), "Days").scroll.unwrap();
        assert_eq!(across.position, Some(shown), "{asked}");
    }
}

#[test]
fn seeded_a_long_list_goes_where_no_row_is_mounted_yet() {
    use exact_windows::tree::Movement::{Line, Percent};
    let mut display = open(
        r#"component App:
  view:
    list aria-label="Pages" width=200 height=200 virtualized=true estimated-item-height=1000 scroll-snap-type="y mandatory":
      for n in range(1000) key=n:
        column width=200 height=1000 flex-shrink=0:
          box width=200 height=10 scroll-snap-align="start"
"#,
    );
    let watch = read(&mut display);
    let mut to = |movement| {
        let action = Action::Scroll([None, Some(movement)]);
        act(&mut display, &watch, "Pages", action);
        named(&watch.tree(), "Pages").scroll.unwrap()[1].position
    };
    let first = to(Line(1.)).unwrap();
    assert!(first > 0. && first < 0.01, "{first}");
    for place in [50., 100., 0.] {
        assert_eq!(to(Percent(place)), Some(place));
    }
}

#[test]
fn seeded_a_pane_behind_a_modal_route_is_disabled() {
    let mut display = open(
        r#"routes nav:
  home "/" Home:
    edit "/edit" modal Edit
component App:
  action edit:
    nav = push(nav, "/edit")
  view:
    column:
      button "Edit" press=edit
      scroll aria-label="Notes" width=100 height=100:
        box height=400 flex-shrink=0
      outlet
component Home:
  view:
    text "Home"
component Edit:
  view:
    button "Close"
"#,
    );
    let watch = read(&mut display);
    let usable = |name| named(&watch.tree(), name).enabled;
    assert!(usable("Notes"));
    act(&mut display, &watch, "Edit", Action::Press);
    assert_eq!([usable("Notes"), usable("Close")], [false, true]);
}

#[test]
fn seeded_a_client_can_write_windows_line_breaks_in_a_textarea() {
    let mut display = open(
        r#"component App:
  state note = ""
  action write(v: string):
    note = v
  view:
    textarea value=note input=write aria-label="Note"
"#,
    );
    let watch = read(&mut display);
    let text = "one\r\ntwo".to_owned();
    act(&mut display, &watch, "Note", Action::Write(text));
    let tree = watch.tree();
    assert_eq!(named(&tree, "Note").value.as_deref(), Some("one\ntwo"));
}

#[test]
fn seeded_a_client_can_complete_a_journey_without_the_pointer() {
    let mut display = open(PAGE);
    let watch = read(&mut display);
    act(&mut display, &watch, "Add one", Action::Press);
    named(&watch.tree(), "Count 1");
    act(&mut display, &watch, "Off", Action::Press);
    named(&watch.tree(), "Count 1");
    act(&mut display, &watch, "Name", Action::Focus);
    assert!(named(&watch.tree(), "Name").focused);
    act(&mut display, &watch, "Name", Action::Write("Grace".into()));
    assert_eq!(named(&watch.tree(), "Name").value.as_deref(), Some("Grace"));
    // The editor over the field shows the same text as the app's own write.
    let forms = display.forms();
    let shown = forms.active.unwrap().published;
    assert_eq!((shown.text.as_str(), shown.applied), ("Grace", 0));
    assert!(shown.serial > 0);
    act(&mut display, &watch, "Code", Action::Write("x".into()));
    let code = named(&watch.tree(), "Code").clone();
    assert!(code.read_only && !named(&watch.tree(), "Name").read_only);
    assert_eq!(code.value.as_deref(), Some("Fixed"));

    // The removed element's requests go nowhere, and its place is not reused.
    let removed = named(&watch.tree(), "Remove").id;
    act(&mut display, &watch, "Remove", Action::Press);
    assert!(watch.tree().at(removed).is_none());
    let message = display.targets().act(removed, Action::Press);
    display.deliver(message, |frame, _| Ok(frame)).unwrap();

    act(&mut display, &watch, "Ask", Action::Show);
    let ask = named(&watch.tree(), "Ask").bounds;
    assert!(
        !ask.is_empty(),
        "{ask:?} {:?}",
        display.host.presented().unwrap().scrollers
    );
    act(&mut display, &watch, "Ask", Action::Press);
    let tree = watch.tree();
    assert_eq!(
        outline(&tree),
        [(Kind::Dialog, "Sure?"), (Kind::Button, "Yes")]
    );
    let yes = named(&tree, "Yes");
    assert!(yes.enabled && yes.focusable);
    act(&mut display, &watch, "Yes", Action::Press);
    named(&watch.tree(), "People");
}

#[test]
fn a_queued_close_cannot_dismiss_a_later_opening() {
    let mut display = open(PAGE);
    let watch = read(&mut display);
    act(&mut display, &watch, "Ask", Action::Press);
    let old = named(&watch.tree(), "Sure?").id;
    let queued = display.targets().act(old, Action::CloseDialog);
    act(&mut display, &watch, "Sure?", Action::CloseDialog);
    act(&mut display, &watch, "Ask", Action::Press);
    assert!(watch.tree().at(old).is_none());
    display.deliver(queued, |frame, _| Ok(frame)).unwrap();
    named(&watch.tree(), "Sure?");
}

#[test]
fn closing_a_covered_dialog_preserves_the_active_opening() {
    let mut display = open(
        r#"component App:
  action stack:
    showModal("under")
    showModal("ask")
  action dismiss:
    close("under")
  view:
    column:
      button "Stack" press=stack testId="ask"
      dialog id="under" aria-label="Under":
        button "Cancel" command="close" commandfor="under"
      dialog id="ask" aria-label="Confirm":
        button "Done" command="close" commandfor="ask"
        button "Dismiss lower" press=dismiss
"#,
    );
    let watch = read(&mut display);
    act(&mut display, &watch, "Stack", Action::Focus);
    act(&mut display, &watch, "Stack", Action::Press);
    act(&mut display, &watch, "Dismiss lower", Action::Focus);
    let active = named(&watch.tree(), "Confirm").id;
    let queued = display.targets().act(active, Action::CloseDialog);
    act(&mut display, &watch, "Dismiss lower", Action::Press);
    assert_eq!(named(&watch.tree(), "Confirm").id, active);
    assert!(named(&watch.tree(), "Dismiss lower").focused);
    display.deliver(queued, |frame, _| Ok(frame)).unwrap();
    assert!(named(&watch.tree(), "Stack").focused);
}

#[test]
fn a_close_request_ends_when_cancel_replaces_the_opening() {
    let mut display = open(
        r#"component App:
  action replace:
    close("ask")
    showModal("ask")
  view:
    column:
      button "Ask" command="show-modal" commandfor="ask"
      dialog id="ask" aria-label="Confirm" cancel=replace:
        button "Done" command="close" commandfor="ask"
"#,
    );
    let watch = read(&mut display);
    act(&mut display, &watch, "Ask", Action::Press);
    let old = named(&watch.tree(), "Confirm").id;
    act(&mut display, &watch, "Confirm", Action::CloseDialog);
    assert_ne!(named(&watch.tree(), "Confirm").id, old);
}

#[test]
fn a_close_handler_can_reopen_without_accepting_an_old_close() {
    let mut display = open(
        r#"component App:
  state first = true
  action again:
    if first:
      first = false
      showModal("ask")
  view:
    column:
      input aria-label="Name"
      button "Ask" command="show-modal" commandfor="ask"
      dialog id="ask" aria-label="Confirm" close=again:
        button "Done" command="close" commandfor="ask"
"#,
    );
    let watch = read(&mut display);
    act(&mut display, &watch, "Ask", Action::Press);
    let old = named(&watch.tree(), "Confirm").id;
    let queued = display.targets().act(old, Action::CloseDialog);
    act(&mut display, &watch, "Confirm", Action::CloseDialog);
    display.deliver(queued, |frame, _| Ok(frame)).unwrap();
    assert_ne!(named(&watch.tree(), "Confirm").id, old);
    act(&mut display, &watch, "Confirm", Action::CloseDialog);
    named(&watch.tree(), "Ask");
}

#[test]
fn reopening_in_one_action_publishes_a_new_dialog_without_an_expose() {
    let mut display = open(
        r#"component App:
  action again:
    close("ask")
    showModal("ask")
  view:
    column:
      input aria-label="Name"
      button "Ask" command="show-modal" commandfor="ask"
      dialog id="ask" aria-label="Confirm":
        button "Again" press=again
"#,
    );
    let watch = read(&mut display);
    act(&mut display, &watch, "Ask", Action::Press);
    let old = named(&watch.tree(), "Confirm").id;
    act(&mut display, &watch, "Again", Action::Press);
    assert_ne!(named(&watch.tree(), "Confirm").id, old);
    act(&mut display, &watch, "Confirm", Action::CloseDialog);
    named(&watch.tree(), "Ask");
}

#[test]
fn a_dialog_can_require_an_explicit_button_to_close() {
    let page = PAGE.replace("dialog id=", "dialog closedby=\"none\" id=");
    let mut display = open(&page);
    let watch = read(&mut display);
    act(&mut display, &watch, "Ask", Action::Press);
    act(&mut display, &watch, "Sure?", Action::CloseDialog);
    act(&mut display, &watch, "Yes", Action::Press);
    named(&watch.tree(), "People");
}

#[test]
fn seeded_no_reader_means_no_tree() {
    let mut display = open(PAGE);
    let places = |display: &Display<Standard>| display.host.presented().unwrap().places.len();
    assert_eq!(places(&display), 0);
    let watch = read(&mut display);
    assert!(places(&display) > 30);
    drop(watch);
    click(&mut display, "more");
    assert_eq!(places(&display), 0);
}

#[test]
fn a_description_pair_in_a_grouped_list_is_one_stop() {
    let source = r#"component App:
  view:
    list listStyle="inset-grouped":
      section:
        dl:
          dt:
            text "Meaning"
          dd:
            text "Cat"
"#;
    let mut display = open(source);
    let watch = read(&mut display);
    let tree = watch.tree();
    named(&tree, "Meaning, Cat");
    let all = outline(&tree);
    let texts = ["Meaning", "Cat"];
    assert!(!all.iter().any(|(_, name)| texts.contains(name)), "{all:?}");
}

const PARAGRAPH: &str = r##"component App:
  state over = false
  action enter(now: bool):
    over = now
  action go:
    openURL("https://go.example/")
  view:
    text width=110:
      text "Read "
      text "one two three four five six" href="https://web.example/" testId="web" hover=enter background-color=(over ? "#00ff00" : "#ff0000")
      text " or "
      text press=go role="button" aria-label="go" testId="go":
        text "g"
        text "o" color="#333333"
      text "."
"##;

fn links(mut display: Display<Standard>) {
    use exact_linux::host::pointing::Cursor;
    let watch = read(&mut display);
    let urls = std::rc::Rc::new(std::cell::RefCell::new(Vec::new()));
    let opened = urls.clone();
    display
        .host
        .on_browse(move |url| opened.borrow_mut().push(url.to_owned()));
    let web = display.host.find("web").unwrap();
    let go = display.host.find("go").unwrap();
    let lines: Vec<_> = display
        .host
        .presented()
        .unwrap()
        .controls
        .iter()
        .filter(|c| c.node == web)
        .map(|c| c.rect)
        .collect();
    assert!(lines.len() >= 2 && lines[0].x > 0, "{lines:?}");
    let first = lines[0];
    let last = *lines.last().unwrap();
    let key = |name| Input::Stroke(name, Default::default(), false);
    send(&mut display, key("Tab"));
    assert_eq!(display.host.focus(), Some(web));
    for r in &lines {
        assert_ne!(pixel(&display, r.x, r.y), 0xff0000);
    }
    send(&mut display, key("Enter"));
    send(&mut display, key("Tab"));
    assert_eq!(display.host.focus(), Some(go));
    send(&mut display, key("Enter"));
    assert_eq!(urls.take(), ["https://web.example/", "https://go.example/"]);
    for r in &lines {
        assert_eq!(pixel(&display, r.x, r.y), 0xff0000);
    }
    send(&mut display, Input::Move(first.x + 1, first.y + 1));
    assert_eq!(display.host.cursor(), Cursor::Link);
    assert_eq!(pixel(&display, last.x, last.y), 0x00ff00);
    send(&mut display, Input::Move(1, first.y + 1));
    assert_eq!(display.host.cursor(), Cursor::Arrow);
    assert_eq!(pixel(&display, last.x, last.y), 0xff0000);
    press(&mut display, 1, first.y + 1);
    press(&mut display, last.x + 1, last.y + 1);
    let (x, y) = middle(&display, "go");
    send(&mut display, Input::Move(x, y));
    assert_eq!(display.host.cursor(), Cursor::Link);
    display.host.touch_down(1, x as f32, y as f32);
    display.host.touch_up(1).unwrap();
    assert_eq!(urls.take(), ["https://web.example/", "https://go.example/"]);

    let tree = watch.tree();
    let paragraph = named(&tree, "Read one two three four five six or go.");
    assert_eq!(paragraph.children.len(), 2);
    let link = named(&tree, "one two three four five six");
    assert_eq!(link.kind, Kind::Link);
    assert!(link.focusable && link.enabled);
    assert_eq!(link.parent, tree.place(paragraph.id));
    assert_eq!(tree.hit(1, first.y + 1).unwrap().id, paragraph.id);
    for r in lines {
        assert!(link.bounds.contains(r.x, r.y));
        assert_eq!(tree.hit(r.x, r.y).unwrap().id, link.id);
    }
    assert_eq!(named(&tree, "go").kind, Kind::Link);
    act(&mut display, &watch, &link.name, Action::Press);
    assert_eq!(urls.take(), ["https://web.example/"]);
}

#[test]
fn seeded_paragraph_links_share_the_painted_lines() {
    links(open(PARAGRAPH));
    #[cfg(windows)]
    links(painted(PARAGRAPH, 96));
}

#[test]
fn seeded_tab_reveals_a_link_below_the_visible_lines() {
    const PAGE: &str = r#"component App:
  view:
    scroll width=120 height=40:
      text "Above" height=100
      text width=110 height=300 overflow="hidden":
        text "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen "
        text "next" testId="next" href="/next"
"#;
    reveal(open(PAGE));
    #[cfg(windows)]
    reveal(painted(PAGE, 96));
}

fn reveal(mut display: Display<Standard>) {
    let id = display.host.find("next").unwrap();
    let visible = |d: &Display<Standard>| {
        d.host
            .presented()
            .unwrap()
            .controls
            .iter()
            .any(|c| c.node == id && !c.rect.intersect(c.clip).is_empty())
    };
    assert!(display
        .host
        .presented()
        .unwrap()
        .controls
        .iter()
        .any(|c| c.node == id && c.rect.y >= 100 && c.clip.is_empty()));
    assert!(!visible(&display));
    send(
        &mut display,
        Input::Stroke("Tab", Default::default(), false),
    );
    assert_eq!(display.host.focus(), Some(id));
    assert!(visible(&display));
}

#[test]
fn seeded_dialog_focus_starts_at_the_first_text_action() {
    for first in [
        r#"text "Go" href="/go""#,
        r#"box press=go role="button" aria-label="Go""#,
        "text:\n          text \"Go\" href=\"/go\"",
    ] {
        let mut display = open(&format!(
            r#"component App:
  state n = 0
  action go:
    n = n + 1
  view:
    column:
      button "Open" command="show-modal" commandfor="ask" testId="open"
      dialog id="ask" aria-label="Ask":
        {first} testId="first"
        button "Later" press=go
        text `${{n}}`
"#
        ));
        click(&mut display, "open");
        assert_eq!(
            display.host.focus(),
            Some(display.host.find("first").unwrap()),
            "{first}"
        );
    }
}

#[test]
fn seeded_styled_links_have_one_ring_per_owner_on_a_line() {
    let d = open(
        r##"component App:
  view:
    text:
      text href="/outer" testId="outer":
        text href="/inner" testId="inner":
          text "A"
          text "B" color="#333333"
"##,
    );
    for name in ["outer", "inner"] {
        let node = d.host.find(name).unwrap();
        assert_eq!(
            d.host
                .presented()
                .unwrap()
                .controls
                .iter()
                .filter(|c| c.node == node)
                .count(),
            1
        );
    }
}

#[test]
fn seeded_touch_drift_keeps_the_link_origin() {
    let mut d = open(
        r#"component App:
  state x = 0
  action tap(e: MouseEvent):
    x = e.offsetX
  view:
    column:
      text:
        text "before "
        text "tap" press=tap role="button" testId="tap"
      text `${x}` testId="log"
"#,
    );
    let id = d.host.find("tap").unwrap();
    let r = d
        .host
        .presented()
        .unwrap()
        .controls
        .iter()
        .find(|c| c.node == id)
        .unwrap()
        .rect;
    let (x, y) = (r.x as f32, r.y as f32 + 2.);
    d.host.touch_down(1, x + 1., y);
    d.host.touch_move(1, x - 2., y).unwrap();
    d.host.touch_up(1).unwrap();
    assert_eq!(d.host.text("log").unwrap(), "-2");
}

#[test]
fn seeded_scrolling_plain_text_reuses_rows_with_places() {
    let mut d = open(
        r#"component App:
  view:
    scroll width=200 height=200:
      for i in range(100) key=i:
        text `Row ${i}` height=20
"#,
    );
    d.host.keep_places(true);
    let mut d = d.host;
    d.present(d.stage()).unwrap();
    let initial = d.stage_static_layers::<true>(Vec::new(), None);
    let before = initial.visited;
    d.present(initial).unwrap();
    d.scroll_root(40).unwrap();
    let scrolled = d.stage_static_layers::<true>(Vec::new(), None);
    assert_eq!(scrolled.scrollers[0].offset, 40.);
    let after = scrolled.visited;
    assert!(after < before, "{after} of {before}");
}
