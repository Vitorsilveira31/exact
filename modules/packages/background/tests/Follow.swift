import XCTest

/// The Simulator schedules no background work, so the page shows the system's refusal.
final class Observe: XCTestCase {
  func testFollow() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    let follow = app.switches["Refresh followed feeds"]
    XCTAssertTrue(app.staticTexts["idle"].waitForExistence(timeout: 15))
    follow.tap()
    XCTAssertTrue(app.staticTexts["System relaunch"].waitForExistence(timeout: 15))
    XCTAssertTrue(app.staticTexts["PermissionDenied"].waitForExistence(timeout: 15))
    follow.tap()
    XCTAssertTrue(app.staticTexts["stopped"].waitForExistence(timeout: 15))
  }
}
