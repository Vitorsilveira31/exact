import XCTest

final class Observe: XCTestCase {
  @MainActor func testVisibleKeys() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launchArguments = ["--url", "exact3:///"]
    app.launch()
    defer { app.terminate() }
    func expect(_ keys: String) {
      XCTAssertTrue(app.staticTexts[keys].waitForExistence(timeout: 15), app.debugDescription)
    }
    expect("w0 w1 w2")
    app.buttons["Swap"].tap()
    expect("w0 x1 w2")
    app.buttons["Shorten"].tap()
    expect("w0 x1")
    app.buttons["Shorten"].tap()
    expect("w0 x1 w2")
    app.buttons["Grow"].tap()
    expect("w0 x1")
    let row = app.staticTexts["x1"]
    let start = row.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
    start.press(
      forDuration: 0.1, thenDragTo: start.withOffset(CGVector(dx: 0, dy: -40)), withVelocity: 60,
      thenHoldForDuration: 0.3)
    expect("x1 w2")
    let edge = app.staticTexts["w2"].coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0))
      .withOffset(CGVector(dx: 210, dy: 10))
    edge.press(
      forDuration: 0.1, thenDragTo: edge.withOffset(CGVector(dx: -180, dy: 0)), withVelocity: 300,
      thenHoldForDuration: 0.3)
    expect("No rows")
  }
}
