import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE")

  func testShowPicker() {
    continueAfterFailure = false
    app.launch()
    let clock = app.buttons["Clock"].firstMatch
    XCTAssertTrue(clock.waitForExistence(timeout: 15), app.debugDescription)
    let wheel = app.pickerWheels.firstMatch
    app.buttons["Hidden"].tap()
    XCTAssertFalse(app.buttons["Second"].exists, app.debugDescription)
    clock.tap()
    XCTAssertFalse(wheel.exists)
    app.buttons["Blocked"].tap()
    XCTAssertFalse(wheel.exists)
    app.buttons["Remove"].tap()
    XCTAssertFalse(wheel.exists)
    app.buttons["Restore"].tap()
    XCTAssertTrue(wheel.waitForExistence(timeout: 10), app.debugDescription)
    app.pickerWheels.element(boundBy: 1).adjust(toPickerWheelValue: "45")
    dismissWheel()
    XCTAssertTrue(
      app.staticTexts["Time is 08:45"].waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertFalse(app.buttons["Attachment"].exists, app.debugDescription)
    let choose = app.buttons["Choose"]
    choose.tap()
    let cancel = app.buttons["Cancel"].firstMatch
    XCTAssertTrue(cancel.waitForExistence(timeout: 10), app.debugDescription)
    cancel.tap()
    XCTAssertTrue(app.staticTexts["Cancelled"].waitForExistence(timeout: 5), app.debugDescription)
    app.buttons["Again"].tap()
    let browse = app.buttons["Browse"].firstMatch
    XCTAssertTrue(browse.waitForExistence(timeout: 10), app.debugDescription)
    if !browse.isSelected { browse.tap() }
    let story = app.cells["story, txt"].firstMatch
    XCTAssertTrue(story.waitForExistence(timeout: 10), app.debugDescription)
    story.tap()
    app.buttons["Open"].firstMatch.tap()
    XCTAssertTrue(
      app.staticTexts["1 story.txt"].waitForExistence(timeout: 10), app.debugDescription)
    app.buttons["Later"].tap()
    XCTAssertTrue(
      app.staticTexts["Timer fired"].waitForExistence(timeout: 20), app.debugDescription)
    XCTAssertFalse(cancel.exists, app.debugDescription)
    XCTAssertTrue(choose.isHittable)
  }

  func dismissWheel() {
    app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.9)).tap()
    XCTAssertTrue(app.pickerWheels.firstMatch.waitForNonExistence(timeout: 5), app.debugDescription)
  }

  func testQuarter() {
    continueAfterFailure = false
    app.launch()
    let quarter = app.buttons["Quarter"].firstMatch
    XCTAssertTrue(quarter.waitForExistence(timeout: 15), app.debugDescription)
    quarter.tap()
    let minutes = app.pickerWheels.element(boundBy: 1)
    XCTAssertTrue(minutes.waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertTrue(app.otherElements["PopoverDismissRegion"].exists, app.debugDescription)
    dismissWheel()
    XCTAssertTrue(app.staticTexts["Quarter at 08:07"].exists, app.debugDescription)
    quarter.tap()
    XCTAssertTrue(minutes.waitForExistence(timeout: 5), app.debugDescription)
    // The app holds 08:07, which is no quarter.
    XCTAssertTrue((minutes.value as? String)?.hasPrefix("00") == true, app.debugDescription)
    app.navigationBars["Quarter"].buttons["Done"].tap()
    XCTAssertTrue(
      app.staticTexts["Quarter at 08:00"].waitForExistence(timeout: 5), app.debugDescription)
    quarter.tap()
    XCTAssertTrue(minutes.waitForExistence(timeout: 5), app.debugDescription)
    minutes.adjust(toPickerWheelValue: "45")
    dismissWheel()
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
