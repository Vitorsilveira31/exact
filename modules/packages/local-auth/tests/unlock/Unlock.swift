import XCTest
import notify

/// Enrolls and answers Face ID with the Simulator's own notifications.
final class Observe: XCTestCase {
  func testUnlock() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    func shows(_ text: String) {
      XCTAssertTrue(app.staticTexts[text].waitForExistence(timeout: 15), "missing \(text)")
    }
    enroll(false)
    app.launch()
    defer { app.terminate() }
    app.buttons["Check"].tap()
    shows("none")
    enroll(true)
    app.buttons["Check"].tap()
    shows("strong-class3")
    shows("yes")

    let sheet = system.staticTexts["Face ID"]
    let phrase = app.staticTexts["correct horse battery staple"]
    // The panel with the button leaves under its prompt, which takes the prompt along.
    app.buttons["Unlock briefly"].tap()
    XCTAssertTrue(sheet.waitForExistence(timeout: 15), "missing the Face ID sheet")
    shows("One at a time")
    shows("Panel gone")
    XCTAssertTrue(sheet.waitForNonExistence(timeout: 15), "the prompt outlived its screen")
    notify_post(Self.face + "match")
    XCTAssertFalse(phrase.waitForExistence(timeout: 2), "a late success showed the phrase")
    shows("locked")

    app.buttons["Unlock"].tap()
    XCTAssertTrue(sheet.waitForExistence(timeout: 15), "missing the Face ID sheet")
    XCTAssertFalse(phrase.exists)
    answer("match", until: phrase)
    shows("authenticated")
    // iOS does not say whether a face or the passcode passed.
    shows("unknown")

    app.buttons["Unlock"].tap()
    XCTAssertTrue(sheet.waitForExistence(timeout: 15), "missing the second Face ID sheet")
    let cancel = system.buttons["Cancel"].firstMatch
    answer("nomatch", until: cancel)
    cancel.tap()
    shows("cancelled")
    XCTAssertFalse(phrase.exists)
  }

  private func enroll(_ enrolled: Bool) {
    let name = "com.apple.BiometricKit.enrollmentChanged"
    var token: Int32 = 0
    notify_register_check(name, &token)
    notify_set_state(token, enrolled ? 1 : 0)
    notify_post(name)
    notify_cancel(token)
  }

  private static let face = "com.apple.BiometricKit_Sim.pearl."

  /// The scan starts some time after the sheet shows and misses an earlier answer.
  private func answer(_ face: String, until effect: XCUIElement) {
    for _ in 0..<15 {
      notify_post(Self.face + face)
      if effect.waitForExistence(timeout: 1) { return }
    }
    XCTFail("\(face) had no effect")
  }
}
