import XCTest

final class Observe: XCTestCase {
  @MainActor func testScenes() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    func shows(_ text: String) {
      XCTAssertTrue(app.staticTexts[text].waitForExistence(timeout: 20), "no \(text)")
    }
    app.launch()
    shows("home saved 0 own 0")
    app.buttons["Open editor"].tap()
    shows("editor saved 0 own 0")

    app.buttons["Add in editor"].tap()
    app.buttons["Add in editor"].tap()
    shows("editor saved 2 own 2")
    // The first scene is open behind the editor or beside it.
    shows("home saved 2 own 0")
  }
}
