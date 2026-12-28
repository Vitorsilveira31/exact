import XCTest

@MainActor final class Observe: XCTestCase {
  func testClearReading() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    let field = app.textFields["Reading"]
    let clear = field.buttons.firstMatch
    XCTAssertTrue(field.waitForExistence(timeout: 10))
    XCTAssertFalse(clear.exists)
    field.tap()
    XCTAssertTrue(clear.waitForExistence(timeout: 5))
    clear.tap()
    XCTAssertTrue(app.staticTexts["[] exits 0"].waitForExistence(timeout: 5))
    XCTAssertFalse(clear.exists)
    XCTAssertTrue(app.keyboards.firstMatch.exists)
    field.typeText("7")
    XCTAssertTrue(app.staticTexts["[7] exits 0"].waitForExistence(timeout: 5))
    XCTAssertTrue(clear.exists)
    let counted = app.textFields["Counted"]
    counted.tap()
    XCTAssertTrue(clear.waitForNonExistence(timeout: 5), app.debugDescription)
    counted.buttons.firstMatch.tap()
    XCTAssertTrue(app.staticTexts["Clears 1"].waitForExistence(timeout: 5))
    app.buttons["Replace"].tap()
    let replacement = app.textFields["Plain"]
    replacement.tap()
    XCTAssertFalse(replacement.buttons.firstMatch.exists)
  }
}
