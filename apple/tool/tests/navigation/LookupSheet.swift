import XCTest

final class Observe: XCTestCase {
  func testLookupSheet() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }

    let open = app.buttons["Open form"]
    XCTAssertTrue(open.waitForExistence(timeout: 15), app.debugDescription)
    open.tap()
    let options = app.buttons["Options"]
    for _ in 0..<2 {
      XCTAssertTrue(options.waitForExistence(timeout: 10), app.debugDescription)
      options.tap()
      let done = app.buttons["Done"].firstMatch
      XCTAssertTrue(done.waitForExistence(timeout: 10), app.debugDescription)
      let start = done.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
      let end = app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.98))
      start.press(forDuration: 0.05, thenDragTo: end, withVelocity: .fast, thenHoldForDuration: 0)
      XCTAssertTrue(done.waitForNonExistence(timeout: 10), app.debugDescription)
    }
    XCTAssertTrue(options.isHittable)
  }
}
