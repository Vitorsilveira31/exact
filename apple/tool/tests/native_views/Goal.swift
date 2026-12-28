import XCTest

@MainActor final class Observe: XCTestCase {
  func testGoalGauge() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let goals = app.descendants(matching: .any).matching(
      NSPredicate(format: "label == 'Daily goal'"))
    let goal = goals.firstMatch
    XCTAssertTrue(goal.waitForExistence(timeout: 10), app.debugDescription)
    func read(_ number: Int) -> Data {
      let spoken = "\(number.formatted()) of \(10.formatted())"
      let value = goals.matching(NSPredicate(format: "value == %@", spoken))
      XCTAssertTrue(value.firstMatch.waitForExistence(timeout: 5), app.debugDescription)
      XCTAssertEqual(goals.count, 1)
      XCTAssertEqual(goal.frame.size, CGSize(width: 64, height: 64))
      XCTAssertEqual(goal.descendants(matching: .any).count, 0)
      XCTAssertFalse(app.staticTexts[String(number)].exists)
      XCTAssertEqual(app.images.count, 0)
      return goal.screenshot().pngRepresentation
    }
    let count = read(6)
    app.buttons["Symbol"].tap()
    let symbol = read(6)
    XCTAssertNotEqual(count, symbol)
    app.buttons["Empty"].tap()
    let empty = read(0)
    app.buttons["Full"].tap()
    let full = read(10)
    XCTAssertEqual(Set([symbol, empty, full]).count, 3)
  }
}
