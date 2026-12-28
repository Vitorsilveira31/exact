//! When a hint opens, what it says and when it closes (LLP 1271.005 D10).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{hints::Shown, tree::Action, Display, Held, Input};
use exact_windows_app::Standard;
use std::time::Duration;
use support::*;

const PAGE: &str = r##"component App:
  state shown = true
  action act:
    shown = false
  view:
    scroll height=400 align-items="start":
      for label in ["One", "Two"] key=label:
        row:
          button label testId=label press=act interestfor="tip" aria-describedby="tip"
          column id="tip" popover="hint" width=120 position-area="right":
            row align-items="start":
              text `Save ${label}` height=60
              text "Ctrl+S"
              text "or a tap" margin-top=50
            text "Saves a copy of the draft that you can send to somebody else"
      button "Ask" testId="ask" commandfor="box" command="show-modal"
      if shown:
        button "Go" testId="go" press=act interestfor="going" aria-keyshortcuts="Shift+Escape"
        text "Closes this" id="going" role="tooltip" popover="manual"
      button "Off" testId="off" disabled=true interestfor="off"
      text "Never shown" id="off" popover="hint"
      box width=10 height=900
      dialog id="box" aria-label="Box":
        button "Inside" testId="inside" press=act interestfor="inside"
        text "About Inside" id="inside" popover="hint"
"##;

/// The page, and the time that its window's clock shows.
struct Page(Display<Standard>, u64);

impl Page {
    fn open() -> Self {
        let mut display = open(PAGE);
        display.delay_hints([Some(300), None]);
        Self(display, 0)
    }

    fn after(&mut self, milliseconds: u64) -> Option<Shown> {
        self.1 += milliseconds;
        self.0.hint(Duration::from_millis(self.1), true, true)
    }

    fn send(&mut self, input: Input) -> Option<Shown> {
        // The window's loop samples each message first.
        let message = self.0.targets().capture(input);
        let message = self.0.sample(message, &mut None, || None).unwrap();
        assert!(self.0.deliver(message, |frame, _| Ok(frame)).unwrap());
        self.after(0)
    }

    fn key(&mut self, key: &'static str) -> Option<Shown> {
        self.send(Input::Stroke(key, Held::default(), false))
    }

    fn point(&mut self, name: &str) -> Option<Shown> {
        let (x, y) = middle(&self.0, name);
        self.send(Input::Move(x, y))
    }

    /// Point at a button until its hint opens.
    fn rest(&mut self, name: &str) -> Shown {
        assert_eq!(self.point(name), None);
        assert_eq!(self.after(299), None);
        self.after(1).unwrap_or_else(|| panic!("no hint of {name}"))
    }
}

#[test]
fn seeded_a_hint_waits_for_the_pointer_and_the_keyboard() {
    let mut page = Page::open();
    let hint = page.rest("One");
    assert_eq!(
        hint.text,
        "Save One Ctrl+S or a tap\r\nSaves a copy of the draft that you can send to somebody else"
    );
    assert_eq!((hint.width, hint.gap, hint.dark), (120, 4, false));
    let at = [hint.opener.x, hint.opener.y, hint.opener.w, hint.opener.h];
    assert_eq!(at, bounds(&page.0, "One"));
    // A hint takes no room on the page.
    assert_eq!(bounds(&page.0, "Two")[1], at[1] + at[3]);
    assert_eq!(page.0.hint_due(), None);
    // The pointer stays on the button.
    let (x, y) = middle(&page.0, "One");
    assert!(page.send(Input::Move(x + 1, y)).is_some());
    // Each row has its own.
    assert!(page.rest("Two").text.starts_with("Save Two"));
    assert_eq!(page.send(Input::Leave), None);
    assert_eq!((page.after(5000), page.0.hint_due()), (None, None));

    // The first key puts the focus on the first button.
    assert_eq!(page.key("Tab"), None);
    let due = page.0.hint_due().unwrap().as_millis() as u64;
    assert_eq!(due, page.1 + 500);
    assert_eq!(page.after(499), None);
    assert!(page.after(1).unwrap().text.starts_with("Save One"));
    assert_eq!(page.key("Tab"), None);
    assert!(page.after(500).unwrap().text.starts_with("Save Two"));
    assert_eq!(page.key("Tab"), None);
    assert_eq!((page.after(5000), page.0.hint_due()), (None, None));
}

#[test]
fn seeded_a_press_a_scroll_and_a_key_close_a_hint_for_good() {
    let mut page = Page::open();
    let (x, y) = middle(&page.0, "One");
    let key = |key| Input::Stroke(key, Held::default(), false);
    for (input, name) in [
        (Input::Wheel(x, y, 0.), "a scroll"),
        (Input::Pan(x, y, 0.), "a sideways scroll"),
        (Input::Context(Some((x, y))), "a press"),
        (key("Escape"), "Escape"),
        (key("End"), "End"),
    ] {
        page.rest("One");
        assert_eq!(page.send(input), None, "{name}");
        assert_eq!(page.after(5000), None, "{name}");
        page.send(Input::Leave);
        // It closes the wait as well.
        page.send(key("Home"));
        page.point("One");
        page.after(100);
        page.send(input);
        assert_eq!(page.after(5000), None, "waiting, {name}");
        page.send(Input::Leave);
    }
    page.send(key("Home"));
    // A press gives the button the focus, but no key did.
    let (x, y) = middle(&page.0, "Two");
    page.send(Input::Down(x, y));
    page.send(Input::Up(x, y));
    assert_eq!(page.after(5000), None);
    // Neither does a finger open a hint, wherever it leaves the pointer.
    send(&mut page.0, Input::Leave);
    let (x, y) = middle(&page.0, "One");
    send(&mut page.0, Input::Move(x, y));
    let mut touched = |at| page.0.hint(Duration::from_millis(page.1 + at), true, false);
    assert_eq!((touched(0), touched(5000)), (None, None));
}

#[test]
fn seeded_escape_closes_the_hint_before_the_dialog() {
    let mut page = Page::open();
    click(&mut page.0, "ask");
    page.rest("inside");
    page.key("Escape");
    assert_eq!(page.after(5000), None);
    middle(&page.0, "inside");
    page.key("Escape");
    let shown = page.0.host.presented().unwrap();
    let inside = page.0.host.find("inside").unwrap();
    assert!(!shown.controls.iter().any(|c| c.node == inside));

    // With another key it is a shortcut of the app.
    page.rest("One");
    let shift = Held {
        shift: true,
        ..Held::default()
    };
    assert_eq!(page.send(Input::Stroke("Escape", shift, false)), None);
    assert!(page.0.host.find("go").is_none());
}

#[test]
fn seeded_a_hint_ends_with_its_button_and_with_its_window() {
    let mut page = Page::open();
    assert_eq!(page.rest("go").text, "Closes this");
    let watch = page.0.targets().watch();
    show(&mut page.0);
    let tree = watch.tree();
    let named = |name| tree.items.iter().find(|e| e.name == name).unwrap();
    assert!(named("One").description.starts_with("Save One"));
    assert_eq!(named("Go").description, "");
    // The tooltip has the hint, and the page does not.
    assert!(!tree.items.iter().any(|e| e.name == "Closes this"));
    let press = page.0.targets().act(named("Go").id, Action::Press);
    page.0.deliver(press, |frame, _| Ok(frame)).unwrap();
    assert_eq!(page.after(0), None);

    // A disabled button has none.
    page.point("off");
    assert_eq!((page.after(5000), page.0.hint_due()), (None, None));

    page.rest("One");
    let now = Duration::from_millis(page.1);
    assert_eq!(page.0.hint(now, false, true), None);
    assert_eq!(page.after(5000), None);
    page.key("Tab");
    assert!(page.after(500).is_some());
    page.0.hint(Duration::from_millis(page.1), false, true);
    // The window comes back with its focus, and nobody used a key.
    assert_eq!(page.after(5000), None);
}
