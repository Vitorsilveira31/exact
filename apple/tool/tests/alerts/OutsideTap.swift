import XCTest

final class Observe: XCTestCase {
  func testATapOutsideCancelsAndCloses() {
    let app = XCUIApplication(bundleIdentifier: "org.exact.skeleton.apple-alerts-core.release")
    app.launch()
    for count in 1...2 {
      app.buttons["send"].tap()
      let action = app.buttons["Message"].firstMatch
      XCTAssertTrue(action.waitForExistence(timeout: 4))
      app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.95)).tap()
      guard action.waitForNonExistence(timeout: 4) else {
        return XCTFail("a tap outside left the sheet open")
      }
      XCTAssertEqual(app.staticTexts["state"].label, "none|\(count)")
      XCTAssertEqual(app.staticTexts["cancels"].label, "cancels \(count)")
    }
    app.buttons["send"].tap()
    app.buttons["Message"].firstMatch.tap()
    XCTAssertTrue(app.staticTexts["share|3"].waitForExistence(timeout: 4))
    XCTAssertEqual(app.staticTexts["cancels"].label, "cancels 2")
  }
}
