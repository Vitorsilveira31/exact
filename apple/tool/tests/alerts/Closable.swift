import XCTest

final class Observe: XCTestCase {
  func testEveryAlertHasAButtonThatClosesIt() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    for (opener, buttons, action, log) in [
      ("Styled", ["Delete", "Cancel"], "Delete", "opened, removed, closed"),
      ("Styled", ["Delete", "Cancel"], "Cancel", "opened, closed"),
      ("Bare", ["OK"], "OK", "opened, closed"),
    ] {
      app.launch()
      app.buttons[opener].firstMatch.tap()
      let alert = app.alerts["Delete the note?"]
      XCTAssertTrue(alert.waitForExistence(timeout: 10), opener)
      XCTAssertTrue(alert.staticTexts["You cannot get it back."].exists, "\(opener): the message")
      XCTAssertEqual(Set(alert.buttons.allElementsBoundByIndex.map(\.label)), Set(buttons), opener)
      guard alert.buttons[action].firstMatch.exists else { continue }
      alert.buttons[action].firstMatch.tap()
      XCTAssertTrue(app.staticTexts[log].waitForExistence(timeout: 5), "\(opener), \(action)")
    }
  }
}
