//! The full screen that an app asks for and hears about, without a window (LLP 1271.005 D11).
#![cfg(feature = "standard")]
mod support;
use exact_windows::Input;
use exact_windows_app::Standard;
use support::*;

type Display = exact_windows::Display<Standard>;

const PAGE: &str = r#"type Window = { fullscreen: bool, displayMode: string, width: number }
component App:
  resource view = exactViewport() as shape Window
  action toggle:
    if view.fullscreen:
      exitFullscreen()
    else:
      requestFullscreen()
  action waver:
    exitFullscreen()
    requestFullscreen()
  view:
    column:
      button "Toggle" press=toggle testId="toggle"
      button "Waver" press=waver testId="waver"
      text `${view.fullscreen} ${view.displayMode} ${view.width}` testId="facts"
"#;

#[test]
fn seeded_an_app_asks_for_the_full_screen_and_hears_when_it_has_it() {
    let mut display = open(PAGE);
    let facts = |display: &Display| display.host.text("facts").unwrap();
    assert_eq!(facts(&display), "false browser 400");
    assert_eq!(display.host.take_screen(), None);
    click(&mut display, "toggle");
    assert_eq!(display.host.take_screen(), Some(true));
    // The app hears it from the system, which can refuse.
    assert_eq!(facts(&display), "false browser 400");
    click(&mut display, "toggle");
    assert_eq!(display.host.take_screen(), Some(true));

    display.host.follow_screen(true).unwrap();
    show(&mut display);
    assert_eq!(facts(&display), "true fullscreen 400");
    send(&mut display, Input::Resize((800, 600), 96));
    assert_eq!(facts(&display), "true fullscreen 800");
    // Another report of the same state changes nothing.
    display.host.follow_screen(true).unwrap();
    assert!(!display.host.stale());
    click(&mut display, "toggle");
    assert_eq!(display.host.take_screen(), Some(false));
    display.host.follow_screen(false).unwrap();
    show(&mut display);
    assert_eq!(facts(&display), "false browser 800");

    // The last command of an action decides.
    click(&mut display, "waver");
    assert_eq!(display.host.take_screen(), Some(true));
    assert_eq!(display.host.take_screen(), None);
}
