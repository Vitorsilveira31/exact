import XCTest

/// Only a page that UIKit zoomed out of its source can be dragged down to close it.
final class Observe: XCTestCase {
  func testRouteZoom() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    func shows(_ label: String) {
      XCTAssertTrue(app.staticTexts[label].waitForExistence(timeout: 5), label)
    }
    func dragDown() {
      let start = app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.45))
      let end = app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.9))
      start.press(forDuration: 0.05, thenDragTo: end, withVelocity: .fast, thenHoldForDuration: 0)
    }

    shows("Photos depth 1 asked 0")
    app.buttons["Photo 2"].tap()
    shows("Page 2 depth 2 asked 0")
    dragDown()
    shows("Photos depth 1 asked 0")

    // A page that asks before it closes keeps its place, also when it began to ask after it opened.
    app.buttons["Photo 3"].tap()
    shows("Page 3 depth 2 asked 0")
    app.buttons["Edit"].tap()
    shows("Edited")
    dragDown()
    shows("Page 3 depth 2 asked 0")
    app.navigationBars.buttons.firstMatch.tap()
    shows("Page 3 depth 2 asked 1")
    app.terminate()
    app.launch()

    // Its source can be gone when the page closes.
    app.buttons["Photo 2"].tap()
    shows("Page 2 depth 2 asked 0")
    app.buttons["Lose"].tap()
    app.navigationBars.buttons.firstMatch.tap()
    shows("Photos depth 1 asked 0")
    XCTAssertFalse(app.buttons["Photo 2"].exists)
    app.buttons["Photo 1"].tap()
    shows("Page 1 depth 2 asked 0")
    app.navigationBars.buttons.firstMatch.tap()
    shows("Photos depth 1 asked 0")
  }
}
