import XCTest

final class Observe: XCTestCase {
  /// The Simulator has no camera, so an allowed scanner says that one is missing.
  func testScannerPermission() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    for (answer, status) in [
      ("Don", "Allow the camera for this app in Settings to scan a code."),
      ("Allow", "This device has no camera."),
    ] {
      app.resetAuthorizationStatus(for: .camera)
      app.launch()
      XCTAssertTrue(app.staticTexts["Scan a ticket"].waitForExistence(timeout: 10))
      XCTAssertTrue(app.staticTexts["Reads 13 formats"].waitForExistence(timeout: 10))
      XCTAssertFalse(system.alerts.firstMatch.exists, "Asked before the scanner was active")
      app.buttons["Scan"].tap()
      let prompt = system.alerts.firstMatch
      XCTAssertTrue(prompt.waitForExistence(timeout: 10))
      XCTAssertTrue(prompt.staticTexts["Scan the code on a ticket."].exists)
      prompt.buttons.matching(NSPredicate(format: "label BEGINSWITH %@", answer)).firstMatch.tap()
      XCTAssertTrue(app.staticTexts[status].waitForExistence(timeout: 10))
      app.terminate()
    }
  }
}
