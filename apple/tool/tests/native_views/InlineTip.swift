import XCTest

final class Observe: XCTestCase {
  func testBrowse() { exercise("Browse decks") }
  func testClose() { exercise("Close") }

  func testAdd() { exercise("Add") }

  private func exercise(_ choice: String) {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let action = app.buttons["Browse decks"]
    let add = app.buttons["Add"]
    let count = app.staticTexts["opened"]
    let header = app.staticTexts["collection"]
    XCTAssertTrue(action.waitForExistence(timeout: 10))
    XCTAssertGreaterThan(add.frame.minY - header.frame.maxY, 44)
    app.buttons[choice].tap()
    func checkRetired(_ expected: Int) {
      XCTAssertTrue(count.wait(for: \.label, toEqual: "Opened \(expected)", timeout: 5))
      XCTAssertFalse(action.exists)
      XCTAssertLessThan(add.frame.minY - header.frame.maxY, 5)
    }
    checkRetired(choice == "Close" ? 0 : 1)
    app.terminate()
    app.launch()
    checkRetired(0)
    add.tap()
    checkRetired(1)
  }
}
