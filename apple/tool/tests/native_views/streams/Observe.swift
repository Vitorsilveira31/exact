import XCTest

final class Observe: XCTestCase {
  func testTwoReadersShareAnObservation() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    func expect(_ texts: String...) {
      for text in texts {
        XCTAssertTrue(
          app.staticTexts[text].waitForExistence(timeout: 10), "\(text)\n\(app.debugDescription)")
      }
    }
    func press(_ label: String) { app.buttons[label].tap() }
    STEPS
  }
}
