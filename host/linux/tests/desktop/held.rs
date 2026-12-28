//! What a GTK window draws for a press and for the keyboard's focus.
use super::hover::Page;
use super::*;
use gtk4::StateFlags;

const PAGE: &str = r##"component App:
  state more = false
  action turn:
    more = true
  view:
    column width=400 height=300 background-color="#ffffff":
      button testId="first" aria-label="First" press=turn appearance="none" padding=0 width=100 height=40 background-color="#0000ff":
        :hover:
          background-color="#ffff00"
        :focus-visible:
          background-color="#00ffff"
          #icon:
            background-color="#00ff00"
        :active:
          background-color="#ff0000"
          #icon:
            background-color="#ff00ff"
        view#icon testId="icon" width=20 height=20 background-color="#000000"
      button testId="second" press=turn appearance="none" padding=0 width=100 height=40 background-color="#0000ff":
        :focus-visible:
          background-color="#00ffff"
        text "Second"
      if more:
        button testId="late" press=turn appearance="none" padding=0 width=100 height=40 background-color="#0000ff":
          :active:
            background-color="#ff0000"
          text "Late"
      else:
        button testId="early" press=turn appearance="none" padding=0 width=100 height=40 background-color="#0000ff":
          :active:
            background-color="#ff0000"
          text "Early"
      column tabindex=0 width=100 height=40:
        :focus-visible:
          color="#ff0000"
        input testId="field" aria-label="Field" width=100 height=40 border="none" background-color="#0000ff":
          :focus-visible:
            background-color="#00ffff"
      view testId="bare" width=100 height=40 background-color="#eeeeee":
        :hover:
          background-color="#dddddd"
"##;

const BLACK: u32 = 0xff000000;
const BLUE: u32 = 0xff0000ff;
const RED: u32 = 0xffff0000;
const YELLOW: u32 = 0xffffff00;
const CYAN: u32 = 0xff00ffff;
const GREEN: u32 = 0xff00ff00;
const MAGENTA: u32 = 0xffff00ff;

/// The fill of the first button and of its icon, and the fill of the second button.
fn shown(page: &Page) -> [u32; 3] {
    page.settle();
    let at = |id, x, y| page.pixel(id, x, y);
    [
        at("first", 80., 5.),
        at("icon", 10., 10.),
        at("second", 5., 5.),
    ]
}

#[gtk4::test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_press_shows_on_the_button_and_on_the_child_it_names() {
    let page = Page::pressing(PAGE, &["first", "icon", "second", "bare"], None);
    page.focus();
    let rest = [BLUE, BLACK, BLUE];
    page.point("bare", &[]);
    assert_eq!(shown(&page), rest);
    let hovered = [YELLOW, BLACK, BLUE];
    page.point("first", &[]);
    assert_eq!(shown(&page), hovered);
    page.point("first", &["mousedown", "1"]);
    assert_eq!(shown(&page), [RED, MAGENTA, BLUE]);
    page.point("first", &["mouseup", "1"]);
    assert_eq!(shown(&page), hovered);
    // A release outside the button cancels the press.
    page.point("first", &["mousedown", "1"]);
    page.point("bare", &["mouseup", "1"]);
    assert_eq!(shown(&page), rest);
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_new_button_starts_unpressed() {
    let mut page = Page::pressing(PAGE, &["early"], Some("early"));
    let press = |page: &Page, id| {
        page.widget(id).set_state_flags(StateFlags::ACTIVE, false);
        page.settle();
        assert_eq!(page.pixel(id, 5., 5.), RED);
    };
    press(&page, "early");
    page.turn_to("late", "Late");
    assert_eq!(page.pixel("late", 5., 5.), BLUE);
    press(&page, "late");
}

#[gtk4::test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn the_focus_shows_after_a_key_and_not_after_a_click() {
    let page = Page::pressing(PAGE, &["first", "icon", "second", "field", "bare"], None);
    page.focus();
    let rest = [BLUE, BLACK, BLUE];
    page.point("first", &["click", "1"]);
    page.point("bare", &[]);
    assert!(page.widget("first").has_focus(), "a click gives the focus");
    assert_eq!(shown(&page), rest);

    page.key("Tab");
    assert!(page.widget("second").has_focus());
    assert_eq!(shown(&page), [BLUE, BLACK, CYAN]);
    page.key("shift+Tab");
    assert_eq!(shown(&page), [CYAN, GREEN, BLUE]);
    // A pointer that comes and goes leaves the focus as it was.
    page.point("first", &[]);
    page.point("bare", &[]);
    assert_eq!(shown(&page), [CYAN, GREEN, BLUE]);

    // Clicking the same button leaves GTK's focus in place.
    page.point("first", &["click", "1"]);
    page.point("bare", &[]);
    assert!(page.widget("first").has_focus());
    assert_eq!(shown(&page), rest);

    page.point("second", &["click", "1"]);
    page.point("bare", &[]);
    assert!(page.widget("second").has_focus());
    assert_eq!(shown(&page), rest);

    // A click focuses the field's editor. The surrounding column keeps its resting ink.
    let ink = page.ink("field");
    assert_ne!(ink, [1., 0., 0.]);
    assert_eq!(page.pixel("field", 50., 5.), BLUE);
    page.point("field", &["click", "1"]);
    page.point("bare", &[]);
    assert_eq!(page.pixel("field", 50., 5.), CYAN);
    assert_eq!(page.ink("field"), ink);
}

#[gtk4::test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_press_and_keyboard_focus_replace_the_resting_paint() {
    let source = r##"component App:
  state n = 0
  action go:
    n = n + 1
  view:
    column width=400 height=300 padding=60:
      button "Dim" testId="dim" press=go appearance="none" width=100 height=40 opacity=0.5 -exact-press-opacity=0.5 background-color="#0000ff"
      button testId="draw" press=go appearance="none" width=100 height=40 box-sizing="border-box" padding=0 border="4px solid #0000ff" background-color="#0000ff" scale="2 1":
        :focus-visible:
          color="#ff0000"
          border-color="#00ff00"
          opacity=0.5
          scale=1.5
        :active:
          opacity=0.75
          scale="1 0.5"
        text "Draw"
"##;
    let page = Page::pressing(source, &["dim", "draw"], None);
    page.focus();
    let draw = page.widget("draw");
    let size = || {
        let rect = draw.compute_bounds(&draw.parent().unwrap()).unwrap();
        [rect.width().round() as i32, rect.height().round() as i32]
    };
    let alpha = |id| page.pixel(id, 10., 10.) >> 24;
    assert_eq!(size(), [200, 40]);
    page.point("dim", &["mousedown", "1"]);
    assert!(alpha("dim").abs_diff(64) < 2);
    page.point("dim", &["mouseup", "1"]);
    assert!(alpha("dim").abs_diff(128) < 2);
    page.key("Tab");
    assert!(draw.has_focus());
    assert_eq!(page.ink("draw"), [1., 0., 0.]);
    assert_eq!(size(), [150, 60]);
    assert!(alpha("draw").abs_diff(128) < 2);
    let [a, r, g, b] = page.pixel("draw", 2., 20.).to_be_bytes();
    assert!(a.abs_diff(128) < 2);
    assert_eq!([r, g, b], [0, a, 0], "green at half opacity");
    draw.set_state_flags(StateFlags::ACTIVE, false);
    page.settle();
    assert!(alpha("draw").abs_diff(191) < 2);
    assert_eq!(size(), [100, 20]);
    draw.unset_state_flags(StateFlags::ACTIVE);
    page.settle();
    assert_eq!(size(), [150, 60]);
}

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_press_draws_a_system_colour_as_a_pointer_does() {
    let source = r##"component App:
  state n = 0
  action go:
    n = n + 1
  view:
    column width=400 height=300 accent-color="#7a1fa2":
      button testId="accent" press=go appearance="none" padding=0 width=100 height=40 background-color="#0000ff":
        :hover:
          background-color="AccentColor"
        :active:
          background-color="AccentColor"
          #icon:
            background-color="AccentColor"
        view#icon testId="icon" width=20 height=20 background-color="#000000"
        text "Accent"
      button testId="gray" press=go appearance="none" padding=0 width=100 height=40 background-color="#0000ff":
        :hover:
          background-color="GrayText"
        :active:
          background-color="GrayText"
        text "Gray"
"##;
    let page = Page::pressing(source, &["accent", "icon", "gray"], None);
    let fills = |id| {
        page.enter(Some(id));
        let hovered = page.pixel(id, 90., 5.);
        page.enter(None);
        page.widget(id).set_state_flags(StateFlags::ACTIVE, false);
        page.settle();
        [hovered, page.pixel(id, 90., 5.)]
    };
    assert_eq!(fills("accent"), [0xff7a1fa2; 2]);
    assert_eq!(page.pixel("icon", 5., 5.), 0xff7a1fa2);
    let [hovered, pressed] = fills("gray");
    assert_eq!(hovered, pressed);
}

#[gtk4::test]
#[ignore = "requires an isolated X11 display with xdotool"]
fn a_key_can_focus_the_first_control_with_a_focus_style() {
    let source = r##"component App:
  state more = false
  action show:
    more = true
  view:
    column width=400 height=300:
      button "Start" testId="start" press=show
      button "Open" testId="open" press=show
      if more:
        button testId="late" press=show appearance="none" width=100 height=40 background-color="#0000ff":
          :focus-visible:
            background-color="#00ffff"
          text "Late"
"##;
    let mut page = Page::pressing(source, &["start", "open"], Some("open"));
    page.focus();
    page.point("start", &["click", "1"]);
    page.key("Tab");
    assert!(page.widget("open").has_focus());
    page.turn_to("late", "Late");
    assert!(page.widget("late").grab_focus());
    page.settle();
    assert_eq!(page.pixel("late", 5., 5.), CYAN);
}
