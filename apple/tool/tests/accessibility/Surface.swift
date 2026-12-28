import XCTest

final class Observe: XCTestCase {
  @MainActor func testSurface() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let meter = app.descendants(matching: .any).matching(
      NSPredicate(format: "label == 'Input level'"))
    func becomes(_ says: String, _ element: XCUIElement, _ line: UInt = #line) {
      let expected = expectation(for: NSPredicate(format: says), evaluatedWith: element)
      let result = XCTWaiter.wait(for: [expected], timeout: 10)
      XCTAssertEqual(result, .completed, "\(says): \(app.debugDescription)", line: line)
    }
    becomes("value == '40 percent'", meter.firstMatch)
    XCTAssertEqual(meter.count, 1, app.debugDescription)
    app.buttons["Raise"].tap()
    becomes("value == '75 percent'", meter.firstMatch)

    XCTAssertTrue(app.staticTexts["Zoom 1"].exists, app.debugDescription)
    meter.firstMatch.pinch(withScale: 2, velocity: 2)
    becomes("exists == false", app.staticTexts["Zoom 1"])

    let button = app.buttons["Leave"]
    func drag() {
      let start = meter.firstMatch.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.8))
      start.press(forDuration: 0.05, thenDragTo: start.withOffset(CGVector(dx: 0, dy: -120)))
    }
    let before = button.frame.minY
    drag()
    XCTAssertEqual(button.frame.minY, before, accuracy: 1, "the page took the canvas's drag")
    button.tap()
    drag()
    XCTAssertLessThan(button.frame.minY, before - 40, "the page did not take the drag left to it")
  }
}
