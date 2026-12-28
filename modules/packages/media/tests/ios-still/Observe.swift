import XCTest

final class Observe: XCTestCase {
  func testStillPermission() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    // A simulator with permission has no camera.
    for (answer, reason) in [("Don", "denied"), ("Allow", "missing")] {
      app.resetAuthorizationStatus(for: .camera)
      app.launch()
      let prompt = system.alerts.firstMatch
      XCTAssertTrue(prompt.waitForExistence(timeout: 12))
      XCTAssertTrue(prompt.staticTexts["Take a photo."].exists)
      prompt.buttons.matching(NSPredicate(format: "label BEGINSWITH %@", answer)).firstMatch.tap()
      let status = app.staticTexts[reason].firstMatch
      XCTAssertTrue(status.waitForExistence(timeout: 10))
      app.buttons["Turn"].firstMatch.tap()
      XCTAssertTrue(status.waitForExistence(timeout: 10))
      let shutter = app.buttons["Take photo"].firstMatch
      shutter.tap()
      XCTAssertTrue(shutter.isEnabled)
      XCTAssertTrue(status.exists)
      app.terminate()
    }
  }
}
