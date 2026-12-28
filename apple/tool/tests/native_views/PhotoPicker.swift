import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")

  func testSwipe() {
    continueAfterFailure = false
    app.launch()
    let choose = app.buttons["Choose"]
    let cancel = app.buttons["Cancel"].firstMatch
    XCTAssertTrue(choose.waitForExistence(timeout: 15), app.debugDescription)
    for count in 1...2 {
      choose.tap()
      XCTAssertTrue(cancel.waitForExistence(timeout: 30), app.debugDescription)
      if count == 1 {
        let bar = cancel.coordinate(withNormalizedOffset: CGVector(dx: 1.7, dy: 0.5))
        bar.press(forDuration: 0.05, thenDragTo: bar.withOffset(CGVector(dx: 0, dy: 700)))
      } else {
        cancel.tap()
      }
      XCTAssertTrue(
        app.staticTexts["Closed \(count)"].waitForExistence(timeout: 10), app.debugDescription)
    }
  }
}
