import XCTest

final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
  private let home = XCUIApplication(bundleIdentifier: "com.apple.springboard")

  @MainActor private func press(_ title: String, cold: Bool = false) {
    XCUIDevice.shared.press(.home)
    XCUIDevice.shared.press(.home)
    let icon = home.icons["Quick Notes"]
    XCTAssertTrue(icon.waitForExistence(timeout: 20))
    for _ in 0..<5 where !icon.isHittable { home.swipeLeft() }
    icon.press(forDuration: 1.5)
    let row = home.buttons[title]
    XCTAssertTrue(row.waitForExistence(timeout: 20), home.debugDescription)
    if cold { app.terminate() }
    row.tap()
    XCTAssertTrue(app.wait(for: .runningForeground, timeout: 20))
  }

  @MainActor func testEdits() {
    continueAfterFailure = false
    app.launch()
    XCTAssertTrue(app.buttons["New note"].waitForExistence(timeout: 20))
    press("New note")
    XCTAssertTrue(app.buttons["Draft"].waitForExistence(timeout: 20))
    press("Draft")
    XCTAssertTrue(app.buttons["Draft!"].waitForExistence(timeout: 20))
    press("Draft!", cold: true)
    XCTAssertTrue(app.buttons["Draft!!"].waitForExistence(timeout: 20))
  }
}
