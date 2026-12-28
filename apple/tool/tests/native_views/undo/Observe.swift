import XCTest

final class Observe: XCTestCase {
  func testUndo() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let undo = app.buttons["Undo"]
    let count = app.staticTexts["count"]
    XCTAssertTrue(undo.waitForExistence(timeout: 10))
    undo.tap()
    XCTAssertTrue(count.wait(for: \.label, toEqual: "Strokes 3", timeout: 3))
    undo.press(forDuration: 1.5)
    XCTAssertTrue(count.wait(for: \.label, toEqual: "Strokes 0", timeout: 3))
    XCTAssertFalse(undo.exists)
    app.buttons["Draw"].tap()
    XCTAssertTrue(undo.waitForExistence(timeout: 3))
    undo.tap()
    XCTAssertTrue(count.wait(for: \.label, toEqual: "Strokes 3", timeout: 3))
  }
}
