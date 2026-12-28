import XCTest

final class PreviewTests: XCTestCase {
  func testPreview() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    func select(_ id: String) {
      let row = app.descendants(matching: .any)[id].firstMatch
      XCTAssertTrue(row.waitForExistence(timeout: 20), app.debugDescription)
      row.tap()
      app.buttons["preview"].tap()
    }
    select("budget")
    let document = app.descendants(matching: .any).matching(
      NSPredicate(format: "label CONTAINS %@ OR value CONTAINS %@", "Seen in", "Seen in")
    ).firstMatch
    XCTAssertTrue(
      document.waitForExistence(timeout: 20), app.debugDescription)
    XCTAssertFalse(app.staticTexts["Closed"].exists)
    app.buttons["QLOverlayDoneButtonAccessibilityIdentifier"].firstMatch.tap()
    // Without its delegate the closed preview gives no answer.
    let answers = ANSWERS
    XCTAssertTrue(app.buttons["budget"].waitForExistence(timeout: 20), app.debugDescription)
    XCTAssertEqual(
      app.staticTexts["Closed"].waitForExistence(timeout: answers ? 20 : 3), answers,
      app.debugDescription)
    guard answers else { return }
    XCTAssertFalse(app.staticTexts["This document cannot be shown."].exists)

    select("letter")
    XCTAssertTrue(
      app.staticTexts["This document cannot be shown."].waitForExistence(timeout: 20),
      app.debugDescription)
  }
}
