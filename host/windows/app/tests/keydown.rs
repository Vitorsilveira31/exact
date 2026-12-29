//! `keydown` without a window (LLP 1271.002 D6).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{Display, Held, Input::*};
use exact_windows_app::Standard;
use support::*;

const NONE: Held = Held {
    control: false,
    alt: false,
    shift: false,
    meta: false,
};
const SHIFT: Held = Held {
    shift: true,
    ..NONE
};

const PAGE: &str = r##"component App:
  state log = ""
  state on = true
  action outer(k: string, e: KeyboardEvent):
    log = `${log}${k}${e.shiftKey ? "+shift" : ""}${e.ctrlKey ? "+ctrl" : ""}${e.repeat ? "+repeat" : ""} `
  action field(k: string):
    log = `${log}field:${k} `
    if k == "Escape":
      preventDefault()
  action keep(k: string):
    if k == "Enter":
      log = `${log}kept `
      preventDefault()
  action press:
    log = `${log}press `
  action short:
    log = `${log}shortcut `
  view:
    column keydown=outer:
      button "Plain" testId="plain" press=press
      button "Kept" testId="kept" keydown=keep press=press
      button "Short" aria-keyshortcuts="K" press=short
      input keydown=field testId="name" aria-label="Name"
      text log testId="log"
"##;

fn log(display: &Display<Standard>) -> String {
    let log = display.host.text("log").unwrap_or_default();
    log.trim_end().to_owned()
}

fn focused(id: &str) -> Display<Standard> {
    let mut display = open(PAGE);
    let node = display.host.find(id).unwrap();
    display.host.set_focus(Some(node));
    show(&mut display);
    display
}

#[test]
fn seeded_the_page_hears_each_key_as_the_web_names_it() {
    let mut display = open(PAGE);
    for input in [
        Typed('a', NONE, false),
        Typed('A', SHIFT, false),
        Typed('é', NONE, true),
        Stroke("ArrowDown", NONE, false),
        Stroke(
            "s",
            Held {
                control: true,
                ..NONE
            },
            false,
        ),
    ] {
        send(&mut display, input);
    }
    assert_eq!(log(&display), "a A+shift é+repeat ArrowDown s+ctrl");
}

#[test]
fn seeded_an_action_can_keep_a_key_from_its_button() {
    for (id, expected) in [("plain", "Enter press"), ("kept", "kept Enter")] {
        let mut display = focused(id);
        send(&mut display, Stroke("Enter", NONE, false));
        assert_eq!(log(&display), expected);
    }
}

#[test]
fn seeded_a_shortcut_takes_its_key_before_the_page() {
    let mut display = open(PAGE);
    send(&mut display, Typed('k', NONE, false));
    assert_eq!(log(&display), "shortcut");
}

#[test]
fn seeded_a_page_behind_a_dialog_hears_nothing() {
    let source = r#"component App:
  state log = ""
  action page(k: string):
    log = `${log}page:${k} `
  action inside(k: string):
    log = `${log}dialog:${k} `
  action ask:
    showModal("ask")
  view:
    column keydown=page:
      button "Ask" testId="open" press=ask
      text log testId="log"
      dialog id="ask" aria-label="Ask" keydown=inside:
        button "Yes"
"#;
    let mut display = open(source);
    send(&mut display, Typed('a', NONE, false));
    click(&mut display, "open");
    send(&mut display, Typed('b', NONE, false));
    assert_eq!(log(&display), "page:a dialog:b");
}

#[test]
fn stopping_a_key_keeps_the_default_button_press() {
    let mut display = open(&PAGE.replace("preventDefault()", "stopPropagation()"));
    let kept = display.host.find("kept").unwrap();
    display.host.set_focus(Some(kept));
    show(&mut display);
    send(&mut display, Stroke("Enter", NONE, false));
    assert_eq!(log(&display), "kept press");
}
