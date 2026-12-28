import XCTest

final class Observe: XCTestCase {
  @MainActor func testKeyRelease() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    func shows(_ text: String, _ line: UInt = #line) {
      let found = app.staticTexts[text].waitForExistence(timeout: 10)
      XCTAssertTrue(found, "\(text): \(app.debugDescription)", line: line)
    }
    shows("Searches 0")
    app.typeKey(XCUIKeyboardKey.space, modifierFlags: [])
    shows("Log DU")

    // The press opens a sheet over the page that heard it.
    app.typeKey("o", modifierFlags: [])
    XCTAssertTrue(app.buttons["Done"].waitForExistence(timeout: 10), app.debugDescription)
    app.buttons["Done"].tap()
    shows("Log DUDC")

    // Return leaves the field while its key is down. `XCUIKeyboardKey.return` sends no press.
    app.textFields["Answer"].tap()
    app.typeKey("\n", modifierFlags: [])
    shows("Field DU")

    // A field that hears only the release keeps the press from the page.
    app.textFields["Search"].tap()
    app.typeKey("x", modifierFlags: [])
    shows("Searches 1")
    shows("Log DUDC")
  }
}
