import XCTest

final class Observe: XCTestCase {
  func testHitShape() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let round = app.buttons["Go"]
    XCTAssertTrue(round.waitForExistence(timeout: 10), app.debugDescription)
    func press(_ button: XCUIElement, _ x: CGFloat, _ y: CGFloat, _ expected: String) {
      let origin = button.coordinate(withNormalizedOffset: .zero)
      origin.withOffset(CGVector(dx: x, dy: y)).tap()
      let shown = app.staticTexts[expected].waitForExistence(timeout: 5)
      XCTAssertTrue(shown, "(\(x), \(y)): \(app.debugDescription)")
    }
    press(round, 32, 32, "Round 1 Under 0 Wide 0")
    press(round, 32, 3, "Round 2 Under 0 Wide 0")
    // The corner of the square is outside the circle, and belongs to the button below it.
    press(round, 3, 3, "Round 2 Under 1 Wide 0")
    press(round, 61, 61, "Round 2 Under 2 Wide 0")
    press(app.buttons["Deck"], 120, 22, "Round 2 Under 2 Wide 1")
  }
}
