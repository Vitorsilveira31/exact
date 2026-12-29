import XCTest

final class Observe: XCTestCase {
  @MainActor func testTabs() {
    let app = XCUIApplication(bundleIdentifier: "org.exact.drawer")
    app.launch()
    let drawer = app.buttons["Drawer"]
    XCTAssertTrue(app.tabBars.buttons["First"].waitForExistence(timeout: 20))

    func saw(_ tab: String, _ name: String, _ layout: String) {
      XCTAssertTrue(
        app.staticTexts["\(tab) saw \(name)"].waitForExistence(timeout: 5),
        "\(layout): \(tab) did not see \(name)")
    }
    /// The bar, the page and the drawer each take their own touches.
    func check(_ layout: String) {
      func middle(_ name: String) -> XCUICoordinate {
        let frame = app.buttons[name].firstMatch.frame
        let offset = CGVector(dx: frame.midX, dy: frame.midY)
        return app.coordinate(withNormalizedOffset: .zero).withOffset(offset)
      }
      let place = middle("Under")
      XCTAssertTrue(drawer.waitForExistence(timeout: 5), layout)
      place.tap()
      saw("first", "drawer", layout)
      middle("Page").tap()
      saw("first", "page", layout)
      app.tabBars.buttons["Second"].tap()
      saw("second", "page", layout)
      place.tap()
      saw("second", "drawer", layout)
      app.tabBars.buttons["First"].tap()

      app.buttons["open"].tap()
      XCTAssertTrue(drawer.waitForNonExistence(timeout: 5), layout)
      place.tap()
      saw("first", "under", layout)
      app.buttons["open"].tap()
      XCTAssertTrue(drawer.waitForExistence(timeout: 5), layout)
      place.tap()
      saw("first", "drawer", layout)
      // XCTest ends the bar at the home indicator, 34 points above the edge.
      XCTAssertGreaterThan(
        app.tabBars.firstMatch.frame.maxY, app.frame.maxY - 36, "\(layout): the bar moved")
    }
    check("no painted box")
    app.buttons["card"].tap()
    check("a painted box")

    let second = app.tabBars.buttons["Second"]
    func tabPoint() -> XCUICoordinate {
      let frame = second.frame
      return app.coordinate(withNormalizedOffset: .zero).withOffset(
        CGVector(dx: frame.midX, dy: frame.midY))
    }
    let oldTab = tabPoint()
    app.buttons["Page"].tap()
    app.buttons["clip"].tap()
    XCTAssertLessThan(second.frame.maxY, app.frame.maxY - 110)
    oldTab.tap()
    saw("first", "page", "outside the clip")
    drawer.tap()
    saw("first", "drawer", "clipped")
    second.tap()
    saw("second", "drawer", "clipped")
    app.tabBars.buttons["First"].tap()

    let covered = tabPoint()
    app.buttons["Edit"].tap()
    let summary = app.buttons["Add note"]
    XCTAssertTrue(summary.waitForExistence(timeout: 5))
    XCTAssertFalse(second.exists && second.isHittable)
    covered.tap()
    summary.tap()
    let field = app.textViews.firstMatch
    XCTAssertTrue(field.waitForExistence(timeout: 5))
    field.tap()
    field.typeText("Draft")
    XCTAssertEqual(field.value as? String, "Draft")
    summary.tap()
    XCTAssertTrue(app.keyboards.firstMatch.waitForNonExistence(timeout: 5))
    XCTAssertFalse(field.exists)
    summary.tap()
    XCTAssertEqual(field.value as? String, "Draft")
    app.buttons["Dismiss"].tap()
    XCTAssertTrue(summary.waitForNonExistence(timeout: 5))
    saw("first", "drawer", "under the sheet")
    second.tap()
    saw("second", "drawer", "after dismissal")
  }
}
