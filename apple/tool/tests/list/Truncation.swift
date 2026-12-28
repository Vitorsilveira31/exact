import XCTest

final class Observe: XCTestCase {
  @MainActor func testTruncation() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    func launch(_ category: String) {
      app.launchArguments = [
        "--url", "exact3:///", "-UIPreferredContentSizeCategoryName", category,
      ]
      app.launch()
    }
    defer { app.terminate() }
    func expect(_ label: String) {
      XCTAssertTrue(app.staticTexts[label].waitForExistence(timeout: 15), app.debugDescription)
    }
    let offer = app.staticTexts["Show full meaning"]
    launch("UICTContentSizeCategoryL")
    expect("Heard false")
    expect("Box 120x48")
    XCTAssertFalse(offer.exists)
    // A third line is cut, and the box keeps its size.
    app.buttons["Lengthen"].tap()
    expect("Heard false true")
    expect("Box 120x48")
    XCTAssertTrue(offer.exists)
    app.buttons["Widen"].tap()
    expect("Heard false true false")
    XCTAssertFalse(offer.exists)
    app.buttons["Widen"].tap()
    expect("Heard false true false true")
    // The words that fit at the default text size are cut at a larger one.
    launch("UICTContentSizeCategoryAccessibilityL")
    expect("Heard true")
    expect("Box 120x48")
  }
}
