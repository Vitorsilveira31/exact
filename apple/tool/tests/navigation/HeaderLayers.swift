import XCTest

final class Observe: XCTestCase {
  func testHeaderLayers() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }

    let bar = app.navigationBars.firstMatch
    func expect(_ text: String) {
      XCTAssertTrue(app.staticTexts[text].waitForExistence(timeout: 10), text)
    }
    func choose(_ item: String) {
      bar.buttons["More"].tap()
      app.buttons[item].tap()
    }

    expect("0 edits, 0 asks")
    choose("Edit")
    expect("1 edits, 0 asks")
    choose("Edit")
    expect("2 edits, 0 asks")
    choose("Reset")
    expect("0 edits, 0 asks")

    bar.buttons["Ask"].tap()
    let count = app.buttons["Count me in"]
    XCTAssertTrue(count.waitForExistence(timeout: 10))
    count.tap()
    app.buttons["Done"].tap()
    expect("0 edits, 1 asks")
    choose("Edit")
    expect("1 edits, 1 asks")

    // A header that was inert gives its layers back.
    let hold = app.buttons["Hold"]
    hold.tap()
    XCTAssertTrue(hold.wait(for: \.isSelected, toEqual: true, timeout: 10))
    hold.tap()
    XCTAssertTrue(hold.wait(for: \.isSelected, toEqual: false, timeout: 10))
    choose("Edit")
    expect("2 edits, 1 asks")
    bar.buttons["Ask"].tap()
    XCTAssertTrue(count.waitForExistence(timeout: 10))
    count.tap()
    app.buttons["Done"].tap()
    expect("2 edits, 2 asks")
  }
}
