//! `tabindex` without a window (LLP 1271.002 D6).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{
    tree::{Action, Kind},
    Display, Held,
    Input::*,
};
use exact_windows_app::Standard;
use support::*;

const NONE: Held = Held {
    control: false,
    alt: false,
    shift: false,
    meta: false,
};

fn page(body: &str) -> Display<Standard> {
    open(&format!(
        r##"component App:
  state log = ""
  state on = false
  state at = 0
  action hear(k: string):
    log = `${{log}}key:${{k}} `
  action move:
    at = -1
  action aim:
    focus("box")
  action check(what: string, checked: bool):
    log = `${{log}}${{what}} `
  view:
    column width=300:
      text log testId="log"
{body}"##
    ))
}

fn log(display: &Display<Standard>) -> String {
    let log = display.host.text("log").unwrap_or_default();
    log.trim_end().to_owned()
}

fn focused(display: &Display<Standard>) -> String {
    let node = display.host.focus();
    let meta = node.and_then(|node| display.host.companion().node(node));
    meta.and_then(|m| m.test_id.clone()).unwrap_or_default()
}

fn key(display: &mut Display<Standard>, name: &'static str) {
    send(display, Stroke(name, NONE, false));
    show(display);
}

fn tabs(display: &mut Display<Standard>, back: bool, count: usize) -> Vec<String> {
    let held = Held {
        shift: back,
        ..NONE
    };
    let step = |_| {
        send(display, Stroke("Tab", held, false));
        show(display);
        focused(display)
    };
    (0..count).map(step).collect()
}

#[test]
fn seeded_tab_takes_positive_indexes_first_and_skips_negative_ones() {
    let mut display = page(
        r##"      button "A" testId="a"
      box testId="box" tabindex=0 height=20
      button "Skip" testId="skip" tabindex=-1
      text "Words" testId="words" tabindex=0
      input testId="second" aria-label="Second" tabindex=2
      button "First" testId="first" tabindex=1
"##,
    );
    let order = ["first", "second", "a", "box", "words", "first"];
    assert_eq!(tabs(&mut display, false, 6), order);
    let back = ["words", "box", "a", "second", "first", "words"];
    assert_eq!(tabs(&mut display, true, 6), back);
    // From an element that Tab skips, it goes on from there.
    click(&mut display, "skip");
    assert_eq!(focused(&display), "skip");
    assert_eq!(tabs(&mut display, false, 1), ["words"]);
}

#[test]
fn seeded_the_index_of_a_link_in_a_paragraph_orders_it() {
    let mut display = page(
        r##"      button "A" testId="a"
      text tabindex=0 testId="paragraph":
        text "Read "
        text "one" href="/one" testId="one"
        text " or "
        text "two" href="/two" testId="two" tabindex=-1
        text " or "
        text "three" press=move role="button" testId="three" tabindex=1
"##,
    );
    let order = ["three", "a", "paragraph", "one", "three"];
    assert_eq!(tabs(&mut display, false, 5), order);
    click(&mut display, "two");
    assert_eq!(focused(&display), "two");
}

#[test]
fn seeded_tab_stops_at_a_scroll_view_before_what_is_in_it() {
    let mut display = page(
        r##"      scroll testId="pane" tabindex=0 height=60:
        button "In" testId="in"
        box height=400
      scroll testId="plain" height=20:
        button "Last" testId="last"
"##,
    );
    assert_eq!(tabs(&mut display, false, 3), ["pane", "in", "last"]);
    assert_eq!(tabs(&mut display, true, 2), ["in", "pane"]);
    key(&mut display, "ArrowDown");
    let shown = display.host.presented().unwrap();
    let offsets: Vec<_> = shown.scrollers.iter().map(|s| s.offset > 0.).collect();
    assert_eq!(offsets, [true, false]);
}

#[test]
fn seeded_a_paragraph_and_the_links_in_it_are_stops() {
    let mut display = page(
        r##"      text testId="words" tabindex=0:
        text "Read "
        text "one" testId="one" press=check("one", true) role="button"
        text " or "
        text "two" testId="two" press=check("two", true) role="button" tabindex=-1
      button "End" testId="end"
"##,
    );
    assert_eq!(tabs(&mut display, false, 3), ["words", "one", "end"]);
    assert_eq!(tabs(&mut display, true, 2), ["one", "words"]);
    for part in ["one", "two"] {
        let shown = display.host.presented().unwrap();
        let node = display.host.find(part);
        let mut controls = shown.controls.iter();
        let rect = controls.find(|c| Some(c.node) == node).unwrap().rect;
        press(&mut display, rect.x + 1, rect.y + 1);
        assert_eq!(focused(&display), part);
    }
    assert_eq!(log(&display), "one two");
}

#[test]
fn seeded_an_index_that_follows_state_moves_the_stop() {
    let mut display = page(
        r##"      button "Move" testId="move" press=move
      box testId="box" tabindex=at height=20
      button "End" testId="end"
"##,
    );
    assert_eq!(tabs(&mut display, false, 3), ["move", "box", "end"]);
    click(&mut display, "move");
    assert_eq!(tabs(&mut display, false, 1), ["end"]);
}

#[test]
fn seeded_a_press_or_a_command_gives_a_box_the_keys() {
    let mut display = page(
        r##"      box testId="box" id="box" tabindex=-1 keydown=hear height=20
      button "Go" testId="go" press=aim
"##,
    );
    key(&mut display, "Enter");
    assert_eq!(log(&display), "");
    click(&mut display, "box");
    key(&mut display, "ArrowDown");
    click(&mut display, "go");
    key(&mut display, "Enter");
    assert_eq!(log(&display), "key:ArrowDown key:Enter");
}

#[test]
fn seeded_a_click_goes_through_a_focus_target_to_its_label() {
    let mut display = page(
        r##"      column tabindex=0 testId="around":
        label:
          text "Agree" testId="agree"
          input type="checkbox" checked=on change=check("box")
        label:
          text "Again" testId="again" tabindex=0
          input type="checkbox" checked=on change=check("again")
"##,
    );
    let [x, y, w, h] = bounds(&display, "agree");
    press(&mut display, x + w / 2, y + h / 2);
    click(&mut display, "again");
    assert_eq!(log(&display), "box again");
}

#[test]
fn seeded_a_progress_bar_takes_tab_but_leaves_clicks_to_its_label() {
    let mut display = page(
        r#"      label:
        text "Notify" testId="title"
        progress value=0.5 aria-label="Upload" width=100 height=20 tabindex=0 testId="bar"
        input type="checkbox" checked=on change=check("notify") testId="check"
"#,
    );
    assert_eq!(tabs(&mut display, false, 1), ["bar"]);
    click(&mut display, "bar");
    assert_eq!(focused(&display), "check");
    let [x, y, w, h] = bounds(&display, "title");
    press(&mut display, x + w / 2, y + h / 2);
    assert_eq!(log(&display), "notify notify");
}

#[test]
fn seeded_a_reader_can_focus_unnamed_stops() {
    let mut display = page(
        r#"      box testId="box" tabindex=0 height=20
      text "" testId="blank" tabindex=0 height=20
      image "assets/sample.png" alt="" width=30 height=30 testId="picture" tabindex=0
      box role="img" testId="icon" tabindex=0 height=20
      box height=20
      text "" height=20
      image "assets/sample.png" alt="" width=30 height=30
"#,
    );
    let watch = display.targets().watch();
    show(&mut display);
    let before = watch.tree();
    let stops = ["box", "blank", "picture", "icon"];
    assert_eq!(before.items.len(), stops.len());
    for (element, expected) in before.items.iter().zip(stops) {
        assert!(element.name.is_empty() && element.focusable && !element.focused);
        let message = display.targets().act(element.id, Action::Focus);
        display.deliver(message, |frame, _| Ok(frame)).unwrap();
        show(&mut display);
        assert_eq!(focused(&display), expected);
        assert!(watch.tree().at(element.id).unwrap().focused);
    }
}

#[test]
fn seeded_a_reader_follows_tab_inside_a_heading_or_control_role() {
    let mut display = page(
        r#"      box role="heading":
        text "Title"
        row:
          box testId="first" tabindex=0 height=20
      box role="button":
        text "Options"
        box testId="second" tabindex=0 height=20
"#,
    );
    let watch = display.targets().watch();
    for (stop, parent) in [("first", Kind::Heading(2)), ("second", Kind::Button)] {
        assert_eq!(tabs(&mut display, false, 1), [stop]);
        let tree = watch.tree();
        let child = tree.items.iter().find(|e| e.focused).unwrap();
        assert_eq!(Some(child.id.node), display.host.focus());
        let whole = &tree.items[child.parent.unwrap() as usize];
        assert_eq!(whole.kind, parent);
        assert_eq!(whole.children.len(), 1);
    }
}

#[test]
fn seeded_the_arrows_of_a_list_box_move_its_one_stop() {
    let mut display = open(
        r##"component App:
  state active = "apple"
  state picked = ""
  action pick(fruit: string):
    picked = fruit
  action move(k: string, e: KeyboardEvent):
    if k == "ArrowDown" || k == "ArrowUp":
      preventDefault()
      let next = active == "apple" ? "banana" : "apple"
      active = next
      focus(next)
  view:
    column:
      column role="listbox" aria-label="Fruits" keydown=move:
        row id="apple" testId="apple" role="option" tabindex=(active == "apple" ? 0 : -1) press=pick("apple"):
          text "Apple"
        text "Banana" id="banana" testId="banana" role="option" tabindex=(active == "banana" ? 0 : -1) press=pick("banana")
      button "Next" testId="next"
      text picked testId="log"
"##,
    );
    assert_eq!(tabs(&mut display, false, 3), ["apple", "next", "apple"]);
    key(&mut display, "ArrowDown");
    assert_eq!(focused(&display), "banana");
    key(&mut display, "Enter");
    assert_eq!(log(&display), "banana");
    assert_eq!(tabs(&mut display, false, 2), ["next", "banana"]);
}

#[test]
fn seeded_a_heading_or_control_role_keeps_the_words_in_its_stops() {
    let mut display = page(
        r#"      box role="heading":
        text "Title"
        box testId="box" tabindex=0:
          text "Sub"
          text "Own" testId="own" tabindex=-1
      box role="button":
        text "Options"
        scroll testId="pane" tabindex=0 height=20:
          text "Inner"
"#,
    );
    let watch = display.targets().watch();
    show(&mut display);
    let tree = watch.tree();
    let named = |name: &str| tree.items.iter().filter(|e| e.name == name).count();
    assert_eq!([named("Sub"), named("Inner")], [0, 0], "{:?}", tree.items);
    let own = tree.items.iter().find(|e| e.name == "Own").unwrap();
    let around = &tree.items[own.parent.unwrap() as usize];
    assert_eq!(Some(around.id.node), display.host.find("box"));
}

#[test]
fn tab_enters_an_unchecked_radio_group_from_either_end() {
    let mut display = page(
        r##"      input type="radio" name="size" aria-label="Small" testId="small"
      input type="radio" name="size" aria-label="Large" testId="large"
      input type="radio" aria-label="One" testId="one" tabindex=1
      input type="radio" name="" aria-label="Two" testId="two"
"##,
    );
    assert_eq!(tabs(&mut display, false, 3), ["one", "small", "two"]);
    assert_eq!(tabs(&mut display, true, 3), ["large", "one", "two"]);
}
