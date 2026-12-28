import XCTest

final class Observe: XCTestCase {
  func testAccountControls() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    func shows(_ label: String) -> Bool {
      app.staticTexts[label].waitForExistence(timeout: 10)
    }
    guard shows("Account signed-out"), shows("Level 2, heard no") else {
      return XCTFail(app.debugDescription)
    }
    app.sliders["Level"].adjust(toNormalizedSliderPosition: 1)
    XCTAssertTrue(shows("Level 10, heard yes"), app.debugDescription)
    app.switches["Alerts"].tap()
    XCTAssertTrue(shows("Alerts on"), app.debugDescription)
    // The stepper is one adjustable element. Its right half adds a step.
    let more = CGVector(dx: 0.75, dy: 0.5)
    let plus = app.descendants(matching: .any)["Count"].coordinate(withNormalizedOffset: more)
    plus.tap()
    XCTAssertTrue(shows("Count 2, saved 2"), app.debugDescription)
    // Held past its last step, it saves 5 once.
    plus.press(forDuration: 3)
    XCTAssertTrue(shows("Count 5, saved 7"), app.debugDescription)
    app.buttons["Day"].tap()
    let ninth = NSPredicate(format: "label CONTAINS 'January 9' OR label CONTAINS '9 January'")
    let day = app.descendants(matching: .any).matching(ninth).firstMatch
    XCTAssertTrue(day.waitForExistence(timeout: 10), app.debugDescription)
    day.tap()
    XCTAssertTrue(shows("Day 2027-01-09"), app.debugDescription)
  }
}
