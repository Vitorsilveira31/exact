import XCTest

final class Observe: XCTestCase {
  func testAQuestionIsInFrontOfTheDialogsOfItsPress() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    for taps in [
      ["Panel"], ["Alert on home", "Again"], ["Menu", "Camera"],
      ["Sheet", "Alert on sheet", "Again"],
      ["Full", "Alert on full", "Again"], ["Full", "Menu on full", "Camera"],
    ] {
      app.launch()
      for tap in taps {
        let button = app.buttons[tap].firstMatch
        XCTAssertTrue(button.waitForExistence(timeout: 10), "\(taps): \(tap)")
        button.tap()
      }
      // `Done` answers only if nothing lies over it.
      let done = app.buttons["Done"].firstMatch
      let front = expectation(for: NSPredicate(format: "isHittable == true"), evaluatedWith: done)
      let shown = XCTWaiter.wait(for: [front], timeout: 10) == .completed
      if shown { done.tap() }
      let answered = shown && app.staticTexts["Answered"].firstMatch.waitForExistence(timeout: 5)
      print("Question \(taps): \(answered ? "answered" : "lost")")
      XCTAssertTrue(answered, "\(taps)")
    }
    // A page of the same press still refuses the question.
    app.launch()
    app.buttons["Push"].firstMatch.tap()
    XCTAssertTrue(app.staticTexts["Refused"].firstMatch.waitForExistence(timeout: 5))
    XCTAssertFalse(app.buttons["Done"].exists)
  }
}
