import XCTest

final class Observe: XCTestCase {
  func testWheelSelect() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "BUNDLE")
    app.launch()
    defer { app.terminate() }
    let wheel = app.pickerWheels.firstMatch
    func shows(_ delay: String, choices: Int, line: UInt = #line) {
      let status = app.staticTexts["Delay \(delay) of \(choices) choices"]
      XCTAssertTrue(status.waitForExistence(timeout: 5), app.debugDescription, line: line)
      XCTAssertEqual(wheel.label, "Delay in seconds", line: line)
      XCTAssertEqual(wheel.value as? String, delay, line: line)
    }
    shows("5", choices: 3)
    app.buttons["Toggle delay"].tap()
    let disabled = app.pickers.firstMatch
    XCTAssertFalse(disabled.isEnabled)
    XCTAssertEqual(disabled.label, "Delay in seconds")
    XCTAssertEqual(disabled.value as? String, "5")
    XCTAssertFalse(wheel.exists)
    app.buttons["Toggle delay"].tap()
    shows("5", choices: 3)
    app.buttons["Add one second option"].tap()
    shows("5", choices: 4)
    wheel.adjust(toPickerWheelValue: "10")
    shows("10", choices: 4)
    app.buttons["menu"].tap()
    app.buttons["Two"].firstMatch.tap()
    shows("2", choices: 4)
    wheel.adjust(toPickerWheelValue: "1")
    shows("1", choices: 4)
  }
}
