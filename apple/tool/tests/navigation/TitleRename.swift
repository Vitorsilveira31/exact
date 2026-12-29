import XCTest

final class Observe: XCTestCase {
  func testTitleRename() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }

    func tap(_ name: String) {
      let element = app.descendants(matching: .any).matching(
        NSPredicate(format: "label == %@", name)
      ).firstMatch
      XCTAssertTrue(element.waitForExistence(timeout: 10), name)
      element.tap()
    }
    tap("First deck")
    let alpine = app.navigationBars["Alpine"]
    XCTAssertTrue(alpine.waitForExistence(timeout: 10))
    alpine.buttons.matching(NSPredicate(format: "label BEGINSWITH %@", "Alpine")).firstMatch.tap()
    tap("Rename")
    let field = app.textFields.firstMatch
    XCTAssertTrue(field.waitForExistence(timeout: 10))
    field.typeText("Summit\n")
    XCTAssertTrue(app.staticTexts["Writes 1"].waitForExistence(timeout: 10))
    XCTAssertTrue(alpine.exists)
    tap("Other deck")
    tap("Finish save")
    let coastal = app.navigationBars["Coastal"]
    XCTAssertTrue(coastal.waitForExistence(timeout: 10))
    coastal.buttons.firstMatch.tap()
    XCTAssertTrue(app.navigationBars["Summit"].waitForExistence(timeout: 10))
    XCTAssertTrue(app.staticTexts["Writes 1"].exists)
  }
}
