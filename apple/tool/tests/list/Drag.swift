import XCTest

final class Observe: XCTestCase {
  @MainActor func testDrag() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    continueAfterFailure = false
    app.launch()
    defer { app.terminate() }
    let row = app.staticTexts["Row 4"]
    XCTAssertTrue(row.waitForExistence(timeout: 15), app.debugDescription)
    func expect(_ trace: String) {
      XCTAssertTrue(
        app.staticTexts["Events \(trace)"].waitForExistence(timeout: 10), app.debugDescription)
    }
    let from = row.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
    let to = from.withOffset(CGVector(dx: 0, dy: -100))
    // The refresh arrives during the hold, a second after this slow drag stops moving.
    // G starts a drag, H records the refresh, R releases at rest, F flings and S settles.
    from.press(forDuration: 0.1, thenDragTo: to, withVelocity: 45, thenHoldForDuration: 2.5)
    expect("GHRS")
    XCTAssertTrue(app.staticTexts["Still"].exists)
    app.buttons["Top"].tap()
    expect("GHRSS")
    from.press(
      forDuration: 0.05, thenDragTo: from.withOffset(CGVector(dx: 0, dy: -220)), withVelocity: 1900,
      thenHoldForDuration: 0)
    expect("GHRSSGFS")
    XCTAssertTrue(app.staticTexts["Forward"].exists)

    // The pager listens only for release. The same delegate serves the unsnapped list above.
    let first = app.staticTexts["Card 0"]
    let initialFrame = first.frame
    let card = first.coordinate(withNormalizedOffset: CGVector(dx: 0.85, dy: 0.5))
    card.press(
      forDuration: 0.05, thenDragTo: card.withOffset(CGVector(dx: -175, dy: 0)), withVelocity: 1450,
      thenHoldForDuration: 0)
    expect("GHRSSGFSP")
    XCTAssertTrue(
      app.staticTexts["Card 1"].wait(for: \.frame, toEqual: initialFrame, timeout: 10),
      app.debugDescription)
  }
}
