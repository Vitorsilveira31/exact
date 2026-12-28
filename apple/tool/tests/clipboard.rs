#![cfg(target_os = "macos")]

#[path = "navigation_forms/observer.rs"]
mod observer;

use exact_apple_tool::{
    build,
    simulator::{simctl, Simulator},
    Result,
};
use std::fs;

/// Builds the app, runs one UI test against it on a fresh simulator and returns the device.
fn observe(name: &str, source: &str, test: &str) -> Result<Simulator> {
    let fixture = tempfile::tempdir().map_err(|e| e.to_string())?;
    let dir = fixture.path();
    let entry = dir.join("app.contract");
    fs::write(
        dir.join("app.json"),
        r#"{"app":{"id":"org.example.copy","name":"Copy"},"grants":["clipboard.write"]}"#,
    )
    .map_err(|e| e.to_string())?;
    fs::write(&entry, source).map_err(|e| e.to_string())?;
    let product = build::build_app_from(
        build::Options {
            simulator: true,
            development: true,
            reference: false,
        },
        name,
        &entry,
    )?;
    let device = Simulator::fresh_named(name)?;
    observer::install(&device.id, &product.bundle)?;
    let test = test.replace("BUNDLE_ID", &product.identifier);
    observer::observe(&device.id, dir, &test, "ClipboardTests")?;
    Ok(device)
}

#[test]
#[ignore = "builds a UIKit product and taps its control on a fresh simulator"]
fn a_contract_control_writes_the_last_committed_text() -> Result<()> {
    let device = observe(
        "clipboard-control",
        r#"component App:
  state message = "Copied from the diary"
  action copy:
    copyText("First write")
    copyText(message)
  view:
    button "Copy entry" press=copy testId="copy-entry"
"#,
        r#"
import XCTest

final class ClipboardTests: XCTestCase {
  func testCopy() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    let button = app.buttons["copy-entry"]
    XCTAssertTrue(button.waitForExistence(timeout: 10), app.debugDescription)
    button.tap()
  }
}
"#,
    )?;
    assert_eq!(simctl(&["pbpaste", &device.id])?, "Copied from the diary");
    Ok(())
}

// A press can mount the chart that it copies. A fullscreen route takes the app's own view out of
// the window. The first timer's revision waits for the notice to finish opening, so the second
// reveals and copies a chart that has no view yet.
#[test]
#[ignore = "builds a UIKit product and copies its charts on a fresh simulator"]
fn a_chart_is_copied_from_a_fullscreen_route_and_while_a_dialog_opens() -> Result<()> {
    observe(
        "clipboard-chart",
        r##"routes nav:
  home "/":
    results "/results" fullscreen
component App:
  state shown = false
  state fresh = false
  state asked = false
  state status = "Ready"
  task early when asked
    after(50, wait)
  task late when asked
    after(200, reveal)
  action present:
    nav = push(nav, "/results")
    copyImage("#results")
  action previous:
    nav = back(nav)
  action copy:
    copyImage("#results")
  action show:
    fresh = true
    copyImage("#fresh")
  action ask:
    asked = true
    showModal("notice")
  action wait:
    status = "Copying"
  action reveal:
    shown = true
    copyImage("#late")
  view:
    main navigationBack="back" width="100%" height="100%" navigationKey=`${top(nav).id}`:
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${e.id}` navigationBar="none" position="absolute" inset=0 padding=80 gap=20:
            button "Open results" press=present testId="open"
            button "Show" press=show testId="show"
            if fresh:
              column id="fresh" width=160 height=60 background-color="#00ff00"
            button "Ask" press=ask testId="ask"
            if shown:
              column id="late" width=160 height=60 background-color="#0000ff"
            dialog id="notice" aria-label="Notice" width="100%" height=300:
              text status
        else:
          column navigationKey=`${e.id}` navigationPresentation="fullscreen" navigationBar="none" position="absolute" inset=0 padding=80 gap=20 background-color="#ffffff":
            column id="results" width=160 height=60 background-color="#ff0000"
            button "Copy chart" press=copy testId="copy"
            button "Done" press=previous testId="done"
"##,
        r#"
import UIKit
import XCTest

final class ClipboardTests: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")

  private func tap(_ id: String) {
    let button = app.buttons[id]
    XCTAssertTrue(button.waitForExistence(timeout: 20), app.debugDescription)
    button.tap()
  }

  // Asking for the type of an item does not raise the paste prompt.
  private func copies(_ id: String) {
    let board = UIPasteboard.general
    board.string = "Keep"
    tap(id)
    let copied = XCTNSPredicateExpectation(
      predicate: NSPredicate { _, _ in board.contains(pasteboardTypes: ["public.png"]) },
      object: nil)
    XCTAssertEqual(XCTWaiter().wait(for: [copied], timeout: 10), .completed, "after \(id)")
  }

  func testCopy() {
    app.launch()
    copies("open")
    copies("copy")
    tap("done")
    copies("show")
    copies("ask")
  }
}
"#,
    )?;
    Ok(())
}
