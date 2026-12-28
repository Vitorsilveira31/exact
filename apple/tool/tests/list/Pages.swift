import XCTest

final class Observe: XCTestCase {
  @MainActor func testPages() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launchArguments = ["--url", "exact3:///"]
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.staticTexts["Row 200"].waitForExistence(timeout: 15), app.debugDescription)
    let list = app.scrollViews.firstMatch
    let feed = list.frame
    func shown() -> String {
      app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'Row '"))
        .allElementsBoundByIndex.filter { $0.frame.intersects(feed) }
        .map { "\($0.label) at \(Int($0.frame.minY - feed.minY))" }.joined(separator: ", ")
    }
    // Each fling to the start asks for a page. It puts 20 rows in front and takes 20 away at the
    // end, after the list came to rest or while it still bounces.
    for (page, row) in [(1, 200), (2, 180), (3, 160)] {
      list.swipeDown(velocity: 6_000)
      XCTAssertTrue(app.staticTexts["Landed \(page)"].waitForExistence(timeout: 15), shown())
      let reader = app.staticTexts["Row \(row)"]
      XCTAssertTrue(reader.exists, "page \(page) left \(shown())")
      let place = reader.frame.minY - feed.minY
      XCTAssertTrue((-1...100).contains(place), "page \(page) left \(shown())")
    }
    // A page that left the reader at the start would have asked for the next one.
    XCTAssertTrue(app.staticTexts["Asked 3"].exists, shown())
  }
}
