import XCTest

final class Observe: XCTestCase {
  func testReview() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let undo = app.buttons["Undo Grade"]
    XCTAssertTrue(undo.waitForExistence(timeout: 10))
    undo.tap()
    XCTAssertTrue(app.staticTexts["Undone"].waitForExistence(timeout: 3))
    XCTAssertFalse(undo.isEnabled)
  }
}
