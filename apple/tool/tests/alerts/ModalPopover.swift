import XCTest

final class Observe: XCTestCase {
  func testPresentation() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launchArguments = ["--dialog-access-witness", "WITNESS"]
    app.launch()
    let accept = app.buttons["Accept"]
    for (button, count) in [("Modal", 1), ("Invoke", 2)] {
      app.buttons[button].tap()
      guard accept.waitForExistence(timeout: 5), accept.isEnabled, accept.isHittable else {
        return XCTFail("Cannot reach the modal button. \(app.debugDescription)")
      }
      XCTAssertFalse(app.buttons["Blocked"].exists)
      XCTAssertEqual(app.buttons["Hidden"].exists, count == 2)
      accept.tap()
      XCTAssertTrue(app.staticTexts["Accepted \(count)"].waitForExistence(timeout: 5))
    }
    app.buttons["Popover"].tap()
    XCTAssertFalse(accept.exists)
    XCTAssertTrue(app.buttons["Modal"].isHittable)
  }
}
