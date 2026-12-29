import XCTest

final class Observe: XCTestCase {
  func testReaderSelection() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let line = app.staticTexts["Chapter selection example"]
    XCTAssertTrue(line.waitForExistence(timeout: 30))
    XCTAssertFalse(app.buttons["Mark Read"].exists)
    line.press(forDuration: 1.1)
    // WebKit can leave just the selection handles until the person taps the word.
    let copy = app.menuItems["Copy"]
    if !copy.waitForExistence(timeout: 3) { line.tap() }
    let mark = app.menuItems["Mark Read"]
    XCTAssertTrue(mark.waitForExistence(timeout: 10))
    XCTAssertTrue(copy.exists)
    XCTAssertTrue(app.menuItems["Look Up"].exists)
    XCTAssertLessThan(mark.frame.minX, copy.frame.minX)
    mark.tap()
    XCTAssertTrue(app.staticTexts["8-17: selection"].waitForExistence(timeout: 10))
  }
}
