import XCTest

final class Observe: XCTestCase {
  func testWidgetRoles() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    defer { app.terminate() }
    app.launch()
    let city = app.searchFields["City"]
    XCTAssertTrue(city.waitForExistence(timeout: 10), app.debugDescription)
    city.tap()
    city.typeText("Oslo\n")
    XCTAssertTrue(app.staticTexts["City Oslo"].waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertEqual(city.value as? String, "Oslo")

    let kelvin = app.buttons["Kelvin"]
    XCTAssertTrue(app.buttons["Celsius"].isSelected && !kelvin.isSelected)
    kelvin.tap()
    let chosen = XCTNSPredicateExpectation(
      predicate: NSPredicate { _, _ in kelvin.isSelected }, object: nil)
    XCTAssertEqual(XCTWaiter.wait(for: [chosen], timeout: 5), .completed)

    // Each group has its name, and the controls in it and beside an open dialog stay reachable.
    for (group, button, result) in [
      ("Chat", "Reply to Ann", "Replied"), ("Seats", "Seat 1A", "Seat 1A"),
      ("New version", "Update", "Updated"),
    ] {
      let inside = app.otherElements[group].buttons[button]
      XCTAssertTrue(inside.exists, "\(group): \(app.debugDescription)")
      inside.tap()
      XCTAssertTrue(app.staticTexts[result].waitForExistence(timeout: 5), group)
    }
    XCTAssertTrue(app.otherElements["Units"].buttons["Celsius"].exists)
    XCTAssertTrue(app.otherElements["Find a city"].searchFields["City"].exists)
  }
}
