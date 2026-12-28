import XCTest

@MainActor final class Observe: XCTestCase {
  func testReadings() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let text = app.textViews.firstMatch
    XCTAssertTrue(text.waitForExistence(timeout: 5))
    let frame = text.frame
    XCTAssertEqual(text.value as? String, "明日は東京に行きます。")
    let capital = text.coordinate(withNormalizedOffset: .zero)
      .withOffset(CGVector(dx: 76, dy: 19))
    let east = capital.withOffset(CGVector(dx: -19, dy: 0))
    capital.tap()
    XCTAssertTrue(app.staticTexts["capital"].waitForExistence(timeout: 3))
    app.buttons["Show readings"].tap()
    XCTAssertTrue(app.buttons["Hide readings"].waitForExistence(timeout: 3))
    XCTAssertEqual(text.frame, frame)
    // A hold on 東 selects 東京 without sending the action for 東.
    east.press(forDuration: 1)
    XCTAssertTrue(app.menuItems["Copy"].waitForExistence(timeout: 3))
    app.menuItems["Copy"].tap()
    XCTAssertTrue(app.staticTexts["capital"].exists)

    app.launch()
    XCTAssertTrue(text.waitForExistence(timeout: 5))
    east.doubleTap()
    XCTAssertTrue(app.menuItems["Copy"].waitForExistence(timeout: 3))
    XCTAssertTrue(app.staticTexts["Tap 東 or 京"].exists)
    capital.tap()
    XCTAssertTrue(app.staticTexts["Tap 東 or 京"].exists)
  }
}
