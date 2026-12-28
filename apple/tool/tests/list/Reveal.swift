import XCTest

final class Observe: XCTestCase {
  @MainActor func testReveal() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launchArguments = ["--url", "exact3:///"]
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.staticTexts["Row 1"].waitForExistence(timeout: 15), app.debugDescription)
    let feed = app.scrollViews.firstMatch.frame
    func shown() -> String {
      app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'Row '"))
        .allElementsBoundByIndex.filter { $0.frame.intersects(feed) }
        .map { "\($0.label) at \(Int($0.frame.minY - feed.minY))" }.joined(separator: ", ")
    }
    // Two rows of three are taller than the estimate, and the last fifty are shorter. From the top
    // the way leads down, and from the last row up, past rows that were never measured.
    for (count, (button, row)) in [
      ("Sixty", 60), ("Late", 180), ("Last", 199), ("Centered", 90), ("Last", 199), ("Late", 180),
      ("Sixty", 60),
    ].enumerated() {
      app.buttons[button].tap()
      check(button, row, count + 1)
    }
    // The app starts this reveal while the list still coasts from its last row.
    app.terminate()
    app.launch()
    XCTAssertTrue(app.staticTexts["Row 1"].waitForExistence(timeout: 15), app.debugDescription)
    app.buttons["Last"].tap()
    check("Last", 199, 1)
    app.scrollViews.firstMatch.swipeDown(velocity: 3_000)
    check("Sixty", 60, 2)

    func check(_ button: String, _ row: Int, _ count: Int) {
      let arrived = app.staticTexts["Reveal \(count) arrived"]
      XCTAssertTrue(arrived.waitForExistence(timeout: 15), "\(button): \(shown())")
      let target = app.staticTexts["Row \(row)"]
      XCTAssertTrue(target.exists, "\(button) ended with \(shown())")
      let place: CGFloat =
        switch button {
        case "Sixty", "Late": target.frame.minY - feed.minY
        case "Centered": target.frame.midY - feed.midY
        default: target.frame.maxY - feed.maxY
        }
      XCTAssertEqual(place, 0, accuracy: 1, "\(button) ended with \(shown())")
    }
  }
}
