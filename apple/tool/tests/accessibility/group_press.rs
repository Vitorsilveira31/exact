#![cfg(target_os = "macos")]

use super::inline_observer as observer;
use exact_apple_tool::{build, simulator::Simulator, Result};
use std::fs;

/// The icon gives the boxes below it their own views, and the page's `testId` covers them all.
const SOURCE: &str = r#"component App:
  state taps = 0
  action tap:
    taps = taps + 1
  view:
    column testId="page" width="100%" height="100%" padding-top=80:
      button press=tap aria-label="Icon" testId="icon":
        image "symbol:back" width=20 height=20
      text `Taps ${taps}` testId="taps"
      column:
        row role="group" aria-label="Outer":
          button "Pen" press=tap testId="pen" height=40
          row role="group" aria-label="Inner":
            button "Ink" press=tap testId="ink" height=40
      column background-color="-exact-fill" padding=10:
        text "Painted"
        column:
          row role="group" aria-label="Colors":
            button "Red" press=tap testId="red" height=40
      column:
        row role="radiogroup" aria-label="Sizes":
          button "Thin" role="radio" aria-checked=false press=tap testId="thin" height=40
      column:
        row role="list" aria-label="Files":
          row role="listitem":
            button "Open" press=tap testId="open" height=40
"#;

#[test]
#[ignore = "taps the buttons of viewless groups in a UIKit app"]
fn buttons_in_a_group_below_an_icon_take_touches() -> Result<()> {
    let fixture = tempfile::tempdir().map_err(|e| e.to_string())?;
    let dir = fixture.path();
    let source = dir.join("app.contract");
    let manifest = r#"{"app":{"id":"org.example.groups","name":"Groups"}}"#;
    fs::write(dir.join("app.json"), manifest).map_err(|e| e.to_string())?;
    fs::write(&source, SOURCE).map_err(|e| e.to_string())?;
    let product = build::build_app_core_from(
        build::Options {
            simulator: true,
            development: true,
            reference: false,
        },
        "group-press",
        &source,
    )?;
    let mut device = Simulator::named(&format!("group-press-{}", std::process::id()))?;
    observer::install(&device.id, &product.bundle)?;
    let test = r#"
import XCTest

final class GroupTests: XCTestCase {
  func testGroups() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.buttons["pen"].waitForExistence(timeout: 10), app.debugDescription)
    for (index, id) in ["pen", "ink", "red", "thin", "open"].enumerated() {
      let button = app.buttons[id]
      XCTAssertTrue(button.isHittable, "\(id) is covered")
      button.tap()
      let taps = app.staticTexts["taps"]
      XCTAssertTrue(taps.wait(for: \.label, toEqual: "Taps \(index + 1)", timeout: 5), id)
    }
    for (group, id) in [("Outer", "pen"), ("Inner", "ink"), ("Colors", "red"), ("Sizes", "thin")] {
      let frame = app.descendants(matching: .any).matching(NSPredicate(format: "label == %@", group))
        .firstMatch.frame
      XCTAssertTrue(frame.contains(app.buttons[id].frame), "\(group) is at \(frame)")
    }
    print("GroupTests tapped every button")
  }
}
"#
    .replace("BUNDLE_ID", &product.identifier);
    let seen = observer::observe(&device.id, dir, &test, "GroupTests");
    device.delete()?;
    seen.map(drop)
}
