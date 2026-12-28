import XCTest

final class Observe: XCTestCase {
  func testLookUp() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let open = app.buttons["open"]
    XCTAssertTrue(open.waitForExistence(timeout: 20), app.debugDescription)
    open.tap()
    let answer = NSPredicate(format: "identifier == 'known' AND label BEGINSWITH 'Has'")
    XCTAssertTrue(
      app.staticTexts.matching(answer).firstMatch.waitForExistence(timeout: 20),
      app.debugDescription)
    let close = app.navigationBars["ephemeral"].buttons.firstMatch

    app.buttons["define"].tap()
    XCTAssertTrue(close.waitForExistence(timeout: 20), app.debugDescription)
    XCTAssertTrue(app.staticTexts["Not closed"].exists, app.debugDescription)
    close.tap()
    XCTAssertTrue(
      app.staticTexts["Closed 1"].waitForExistence(timeout: 10), app.debugDescription)

    app.buttons["leave"].tap()
    XCTAssertTrue(close.waitForExistence(timeout: 7), app.debugDescription)
    XCTAssertTrue(close.waitForNonExistence(timeout: 20), app.debugDescription)
    XCTAssertTrue(open.waitForExistence(timeout: 10), app.debugDescription)
    XCTAssertTrue(open.isHittable, app.debugDescription)
  }
}
