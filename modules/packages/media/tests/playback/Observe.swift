import XCTest

final class Observe: XCTestCase {
  func testLevel() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    XCTAssertTrue(app.staticTexts["Level 0.00"].waitForExistence(timeout: 10))
    // The file is quiet in its first half second and reaches 0.75 in the second one.
    for plays in 1...2 {
      app.buttons["Play"].tap()
      XCTAssertTrue(app.staticTexts["Plays \(plays)"].waitForExistence(timeout: 10))
      XCTAssertTrue(app.staticTexts["Loudest 0.30"].exists, app.debugDescription)
      XCTAssertTrue(app.staticTexts["Level 0.00"].waitForExistence(timeout: 5))
    }
  }
}
