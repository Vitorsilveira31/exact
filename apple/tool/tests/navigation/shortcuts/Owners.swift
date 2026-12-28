import XCTest

final class Observe: XCTestCase {
  // Every button stays enabled and mounted. Only its visibility decides who owns the key.
  @MainActor func testHiddenOwners() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.navigationBars.buttons["Share"].waitForExistence(timeout: 10))
    app.textFields["Editor"].tap()
    var heard = ""
    for (owner, sound) in [(0, "S"), (1, "B"), (2, "G"), (3, ""), (0, "S"), (1, "B")] {
      func shows(_ step: String) {
        let text = app.staticTexts["Owner \(owner) heard \(heard)."]
        XCTAssertTrue(text.waitForExistence(timeout: 10), "\(step): \(app.debugDescription)")
      }
      shows("owner \(owner)")
      app.typeKey("s", modifierFlags: [.command, .shift])
      heard += sound
      shows("the key of owner \(owner)")
      app.buttons["Next"].tap()
    }
    // A key without an owner reaches no hidden button, and the editor keeps the focus.
    XCTAssertEqual(app.textFields["Editor"].value as? String ?? "", "")
  }
}
