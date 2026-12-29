import XCTest

final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
  private let home = XCUIApplication(bundleIdentifier: "com.apple.springboard")

  override func setUp() { continueAfterFailure = false }

  @MainActor private func alert(_ text: String) -> XCUIElement {
    let label = NSPredicate(format: "label CONTAINS %@", text)
    return home.descendants(matching: .any).matching(identifier: "NotificationShortLookView")
      .matching(label).firstMatch
  }

  @MainActor private func shows(_ text: String, line: UInt = #line) {
    XCTAssertTrue(
      app.staticTexts[text].waitForExistence(timeout: 30), app.debugDescription, line: line)
  }

  /// Asks the test for a push with this answer, presses a button on it and reads the outcome.
  @MainActor private func answer(
    _ id: String, _ button: String, _ outcome: String, line: UInt = #line
  ) throws {
    try Data().write(to: URL(fileURLWithPath: "SIGNALS/\(id)"))
    let push = alert("Swap \(id)")
    XCTAssertTrue(push.waitForExistence(timeout: 30), home.debugDescription, line: line)
    push.press(forDuration: 1.5)
    let choice = home.buttons[button]
    XCTAssertTrue(choice.waitForExistence(timeout: 10), home.debugDescription, line: line)
    choice.tap()
    XCTAssertTrue(
      alert(outcome).waitForExistence(timeout: 20), home.debugDescription, line: line)
  }

  @MainActor func test_answers() throws {
    app.launch()
    XCTAssertTrue(app.buttons["Enable"].waitForExistence(timeout: 30))
    app.buttons["Enable"].tap()
    let allow = home.alerts.buttons["Allow"]
    XCTAssertTrue(allow.waitForExistence(timeout: 30), home.debugDescription)
    allow.tap()

    // Without a login nothing leaves the phone. The notice shows over the open app.
    try answer("signed-out", "Accept", "not confirmed")
    alert("not confirmed").tap()
    shows("Request signed-out")

    app.terminate()
    app.launch()
    app.buttons["Sign in"].tap()
    shows("Signed in")
    try answer("open", "Accept", "You have the open shift")
    XCTAssertEqual(app.state, .runningForeground)

    app.terminate()
    try answer("ended", "Accept", "You have the ended shift")
    XCTAssertNotEqual(app.state, .runningForeground)

    app.terminate()
    try answer("taken", "Refuse", "Someone else was faster")

    app.terminate()
    try answer("lost", "Accept", "not confirmed")
    let notice = alert("not confirmed")
    notice.press(forDuration: 1.5)
    XCTAssertFalse(home.buttons["Accept"].waitForExistence(timeout: 3), home.debugDescription)
    let body = NSPredicate(format: "label CONTAINS %@", "not confirmed")
    home.descendants(matching: .any).matching(body).firstMatch.tap()
    shows("Request lost")
  }
}
