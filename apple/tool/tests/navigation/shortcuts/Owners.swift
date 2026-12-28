import XCTest

final class Observe: XCTestCase {
  // Every button stays enabled and mounted. Only its visibility decides who owns the key.
  @MainActor func testHiddenOwners() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.navigationBars.buttons["Share"].waitForExistence(timeout: 10))
    // XCTest can lose the first chord on relaunch. Send it before the editor takes focus.
    app.typeKey("j", modifierFlags: .command)
    app.textFields["Editor"].tap()
    let status = app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'Owner '"))
      .firstMatch
    var heard = ""
    for (owner, sound) in [(0, "S"), (1, "B"), (2, "G"), (3, ""), (0, "S"), (1, "B")] {
      func shows(_ step: String, line: UInt = #line) {
        let expected = "Owner \(owner) heard \(heard)."
        let text = app.staticTexts[expected]
        XCTAssertTrue(
          text.exists || text.waitForExistence(timeout: 5),
          "\(step) expected \(expected), got \(status.exists ? status.label : "no owner status")",
          line: line)
      }
      shows("Before Command-Shift-S")
      app.typeKey("s", modifierFlags: [.command, .shift])
      heard += sound
      shows("After Command-Shift-S")
      app.buttons["Next"].tap()
    }
    // A key without an owner reaches no hidden button, and the editor keeps the focus.
    XCTAssertEqual(app.textFields["Editor"].value as? String ?? "", "")
  }
}
