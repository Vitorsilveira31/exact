import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE")

  func testQuarter() {
    continueAfterFailure = false
    app.launch()
    let quarter = app.buttons["Quarter"].firstMatch
    XCTAssertTrue(quarter.waitForExistence(timeout: 15), app.debugDescription)
    quarter.tap()
    let minutes = app.pickerWheels.element(boundBy: 1)
    XCTAssertTrue(minutes.waitForExistence(timeout: 5), app.debugDescription)
    // The app holds 08:07, which is no quarter.
    XCTAssertTrue((minutes.value as? String)?.hasPrefix("00") == true, app.debugDescription)
    minutes.adjust(toPickerWheelValue: "45")
    app.navigationBars["Quarter"].buttons["Done"].tap()
    XCTAssertTrue(
      app.staticTexts["Quarter at 08:45"].waitForExistence(timeout: 5), app.debugDescription)
  }

  func testReminder() {
    continueAfterFailure = false
    let reminder = app.buttons["Reminder"].firstMatch
    func shows(_ value: String) {
      XCTAssertTrue(
        app.staticTexts["Reminder at \(value)"].waitForExistence(timeout: 5), app.debugDescription)
    }
    func finish(_ button: String) {
      let bar = app.navigationBars["Reminder"]
      bar.buttons[button].tap()
      XCTAssertTrue(bar.waitForNonExistence(timeout: 5), app.debugDescription)
    }
    for zone in ["Asia/Tokyo", "America/New_York"] {
      app.launchEnvironment["TZ"] = zone
      app.launch()
      XCTAssertTrue(reminder.waitForExistence(timeout: 15), app.debugDescription)
      reminder.tap()
      finish("Done")
      shows("2027-01-08T23:30")
      reminder.tap()
      let ninth = NSPredicate(format: "label CONTAINS 'January 9' OR label CONTAINS '9 January'")
      let day = app.descendants(matching: .any).matching(ninth).firstMatch
      XCTAssertTrue(day.waitForExistence(timeout: 5), app.debugDescription)
      day.tap()
      // The row shows the time that Done delivers.
      let row = NSPredicate(format: "label BEGINSWITH '1:00'")
      XCTAssertTrue(
        app.datePickers.buttons.matching(row).firstMatch.waitForExistence(timeout: 5),
        app.debugDescription)
      finish("Done")
      shows("2027-01-09T01:00")
      reminder.tap()
      finish("Cancel")
      shows("2027-01-09T01:00")
    }
  }
}
