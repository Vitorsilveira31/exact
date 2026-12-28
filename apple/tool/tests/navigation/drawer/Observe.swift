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
  }
}
