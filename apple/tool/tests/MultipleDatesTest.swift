import XCTest

final class Observe: XCTestCase {
  func testMultipleDates() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "BUNDLE")
    app.launch()
    defer { app.terminate() }
    func day(_ month: String, _ number: Int) -> XCUIElement {
      let label = NSPredicate(
        format: "label CONTAINS %@ OR label CONTAINS %@", "\(month) \(number)", "\(number) \(month)"
      )
      return app.descendants(matching: .any).matching(label).firstMatch
    }
    func wait(_ item: XCUIElement, line: UInt = #line) {
      XCTAssertTrue(item.waitForExistence(timeout: 10), app.debugDescription, line: line)
    }
    let march = day("March", 8)
    let april = day("April", 2)
    wait(march)
    XCTAssertFalse(day("March", 7).isEnabled)
    march.tap()
    wait(app.staticTexts["2026-03-08"])
    app.buttons["Next Month"].tap()
    wait(april)
    XCTAssertFalse(day("April", 3).isEnabled)
    april.tap()
    wait(app.staticTexts["Selected 2"])
    app.buttons["Previous Month"].tap()
    wait(march)
    XCTAssertTrue(march.isSelected)
    let extra = day("March", 9)
    extra.tap()
    XCTAssertFalse(extra.isSelected)
    XCTAssertTrue(march.isSelected)
    march.tap()
    wait(app.staticTexts["Selected 1"])
    XCTAssertTrue(app.staticTexts["2026-04-02"].exists)
    app.buttons["Next Month"].tap()
    wait(april)
    XCTAssertTrue(april.isSelected)
    april.tap()
    wait(app.staticTexts["Selected 0"])
    app.buttons["Toggle calendar"].tap()
    XCTAssertFalse(april.exists)
    app.buttons["Toggle calendar"].tap()
    wait(april)
  }
}
