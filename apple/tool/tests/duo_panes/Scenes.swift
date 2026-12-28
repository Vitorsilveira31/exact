import XCTest

final class Scenes: XCTestCase {
  @MainActor func testScenes() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    let ask = app.buttons["Ask anyway"]
    XCTAssertTrue(ask.waitForExistence(timeout: 10))
    XCTAssertFalse(app.buttons["Compare in New Window"].exists)
    ask.tap()
    let here = app.buttons["Open here"]
    XCTAssertTrue(here.waitForExistence(timeout: 5))
    XCTAssertFalse(app.staticTexts["Card"].exists)
    here.tap()
    XCTAssertTrue(app.staticTexts["Card"].waitForExistence(timeout: 5))
  }
}
