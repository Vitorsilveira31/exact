import XCTest

/// A language that changes while the app runs turns the open page and keeps what the reader was
/// doing in it.
final class Observe: XCTestCase {
  func testTurned() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let (turn, row) = (app.buttons["turn"], app.buttons["row-9"])
    let (name, draft) = (app.textFields["name"], app.textFields["draft"])
    XCTAssertTrue(turn.waitForExistence(timeout: 10), app.debugDescription)
    func focused(_ field: XCUIElement) -> Bool {
      field.value(forKey: "hasKeyboardFocus") as? Bool ?? false
    }
    func atRight(_ element: XCUIElement) -> Bool { element.frame.midX > app.frame.midX }
    /// Turns the page and waits until its first button is at the other side.
    func turns(_ step: String) {
      let before = atRight(turn)
      turn.tap()
      let moved = XCTNSPredicateExpectation(
        predicate: NSPredicate { _, _ in atRight(turn) != before }, object: nil)
      XCTAssertEqual(XCTWaiter.wait(for: [moved], timeout: 5), .completed, step)
      XCTAssertEqual(atRight(row), atRight(turn), step)
      XCTAssertEqual(atRight(name), atRight(turn), step)
    }
    let start = app.buttons["row-4"].coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
    start.press(
      forDuration: 0.1, thenDragTo: start.withOffset(CGVector(dx: 0, dy: -200)),
      withVelocity: .slow, thenHoldForDuration: 0.5)
    let place = row.frame.minY
    XCTAssertTrue(row.isHittable, "row 9 is not in view")

    name.tap()
    name.typeText(" two")
    XCTAssertFalse(atRight(turn), "the page opens from left to right")
    turns("to the right")
    XCTAssertTrue(focused(name), "the field lost its focus")
    XCTAssertEqual(name.value as? String, "one two")
    app.typeText(" more")
    XCTAssertEqual(name.value as? String, "one two more", "typing stopped")
    XCTAssertEqual(row.frame.minY, place, "the page scrolled")
    turns("back to the left")
    XCTAssertTrue(focused(name), "the field lost its focus on the way back")

    // The app mounts this field again with each direction, so the same check fails for it.
    draft.tap()
    XCTAssertTrue(focused(draft))
    turns("with a field that is mounted again")
    XCTAssertFalse(focused(draft), "a new field passes as the old one")
  }
}
