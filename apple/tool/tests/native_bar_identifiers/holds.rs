use super::*;

/// In the bar and in the page, a tap runs the button's action and a hold opens its menu. A link
/// that shares the menu keeps its `contextmenu` action.
#[test]
#[ignore = "drives a linked release app on the iOS simulator"]
fn a_button_acts_on_a_tap_and_shows_its_menu_on_a_hold() -> exact_apple_tool::Result<()> {
    let dir = tempfile::tempdir().map_err(|e| e.to_string())?;
    let path = dir.path().join("menu-hold.contract");
    let source = r#"routes nav:
  home "/"
component App:
  state at = "C"
  state saved = "nothing"
  state aimed = false
  action go(page: string):
    at = page
  action save(kind: string):
    saved = kind
  action aim:
    aimed = true
  view:
    main width="100%" height="100%" navigationBack="back":
      for e in stack(nav) key=e.id:
        column navigationKey=`${e.id}` width="100%" height="100%" justify-content="center" gap=32 padding=32:
          header:
            h2 "Reader"
            button "Previous" press=go("B") contextPopover="history"
          column id="history" popover="auto" role="menu" aria-label="History":
            for page in ["B", "A"] key=page:
              button `Page ${page}` press=go(page) popovertarget="history" popovertargetaction="hide"
          text `At ${at}`
          button "Compose" press=save("a note") contextPopover="drafts"
          column id="drafts" popover="auto" role="menu":
            button "Older draft" press=save("a draft") popovertarget="drafts" popovertargetaction="hide"
          button "New card" press=save("a card") contextPopover="cards" padding=16 background-color="AccentColor"
          link href="/" contextmenu=aim contextPopover="cards":
            text "Card"
          column id="cards" popover="auto" role="menu":
            button "Copied card" press=save("a copy") popovertarget="cards" popovertargetaction="hide"
          text `Saved ${saved}`
          if aimed:
            text "Aimed"
"#;
    fs::write(&path, source).map_err(|e| e.to_string())?;
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let app = build::build_app_core_from(options, "menu-hold", &path)?;
    let device = Simulator::named_for_automation(&format!("menu-hold-{}", std::process::id()))?;
    device.install(&app)?;
    let test = format!(
        r#"import XCTest
final class Observe: XCTestCase {{
  @MainActor func testHoldMenu() {{
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "{}")
    app.launch()
    let shows = {{ (text: String) in
      XCTAssertTrue(
        app.staticTexts[text].waitForExistence(timeout: 10), "\(text): \(app.debugDescription)")
    }}
    let previous = app.navigationBars.buttons["Previous"]
    XCTAssertTrue(previous.waitForExistence(timeout: 10), app.debugDescription)
    let cases: [(XCUIElement, String, String, String, String)] = [
      (previous, "At C", "Page A", "At A", "At B"),
      (app.buttons["Compose"], "Saved nothing", "Older draft", "Saved a draft", "Saved a note"),
      (app.buttons["New card"], "Saved a note", "Copied card", "Saved a copy", "Saved a card"),
    ]
    for (button, before, row, chosen, tapped) in cases {{
      let choice = app.buttons[row]
      button.press(forDuration: 1.5)
      XCTAssertTrue(choice.waitForExistence(timeout: 10), "\(row): \(app.debugDescription)")
      app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.95)).tap()
      XCTAssertTrue(choice.waitForNonExistence(timeout: 10), row)
      shows(before)
      button.press(forDuration: 1.5)
      XCTAssertTrue(choice.waitForExistence(timeout: 10), "\(row): \(app.debugDescription)")
      choice.tap()
      shows(chosen)
      XCTAssertTrue(choice.waitForNonExistence(timeout: 10), row)
      button.tap()
      shows(tapped)
      XCTAssertFalse(choice.exists, "a tap opened the menu of \(row)")
    }}
    XCTAssertFalse(app.staticTexts["Aimed"].exists)
    app.links["Card"].press(forDuration: 1.5)
    let copied = app.buttons["Copied card"]
    XCTAssertTrue(copied.waitForExistence(timeout: 10), app.debugDescription)
    copied.tap()
    shows("Saved a copy")
    shows("Aimed")
  }}
}}"#,
        app.identifier
    );
    ui::run_xctest(&device, "testHoldMenu", &test)
}
