import XCTest

final class Observe: XCTestCase {
  func testEveryWayToCloseAnActionSheetRunsCloseOnce() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    for (opener, action, log) in [
      ("No cancel", nil, "opened, closed"),
      ("No cancel", "Delete", "opened, removed, closed"),
      ("No cancel", "Keep", "opened, kept, closed"),
      ("Dismissible", nil, "opened, closed"),
      ("Dismissible", "Delete", "opened, removed, closed"),
      ("Press", nil, "opened, kept, closed"),
      ("Press", "Delete", "opened, removed, closed"),
    ] as [(String, String?, String)] {
      app.launch()
      app.buttons[opener].firstMatch.tap()
      let delete = app.buttons["Delete"].firstMatch
      XCTAssertTrue(delete.waitForExistence(timeout: 10), opener)
      if let action {
        app.buttons[action].firstMatch.tap()
      } else {
        XCTAssertFalse(app.buttons["Cancel"].exists, "the tap can hit Cancel")
        app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.95)).tap()
      }
      // A second close would come before the press of Done.
      let closed = app.staticTexts[log].waitForExistence(timeout: 5)
      app.buttons["Done"].firstMatch.tap()
      let ran = closed && app.staticTexts["\(log), done"].waitForExistence(timeout: 5)
      print("Outside \(opener), \(action ?? "beside"): \(ran ? "ran" : "lost")")
      XCTAssertTrue(ran, "\(opener), \(action ?? "beside")")
    }
  }
}
