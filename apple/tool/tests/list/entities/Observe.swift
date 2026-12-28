import XCTest

final class Observe: XCTestCase {
  func testSelectedEntities() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    let (a, b) = (app.buttons["A"], app.buttons["B"])
    XCTAssertTrue(a.waitForExistence(timeout: 10))
    /// The one row under the probe, at the place that the row has now.
    func expectVisible(_ row: String, selected: Bool = false) {
      app.buttons["Request"].tap()
      let frame = app.buttons[row].frame
      let place = [frame.minX, frame.minY, frame.width, frame.height].map { Int($0.rounded()) }
      let seen = "\(row)\(selected ? " selected" : "") \(place)"
      XCTAssertTrue(
        app.staticTexts[seen].waitForExistence(timeout: 5), "\(seen) \(app.debugDescription)")
    }
    func expect(_ keys: String, at offset: Int) {
      XCTAssertTrue(app.staticTexts["Selected [\(keys)]"].waitForExistence(timeout: 5), keys)
      app.buttons["Request"].tap()
      let answer = app.staticTexts["Answer \(offset) [\(keys)]"]
      XCTAssertTrue(answer.waitForExistence(timeout: 5), app.debugDescription)
    }
    expect("", at: 0)
    a.tap()
    expect("A", at: 0)
    // B is on the screen too, but the rectangle lies in C.
    XCTAssertTrue(b.exists)
    expectVisible("C")
    let wide = app.buttons["C"].frame
    app.buttons["Resize"].tap()
    // B wraps, so C also moves.
    let narrow = NSPredicate { row, _ in
      let frame = (row as! XCUIElement).frame
      return frame.minY > wide.minY && frame.width < wide.width
    }
    wait(for: [expectation(for: narrow, evaluatedWith: app.buttons["C"])], timeout: 5)
    expect("A", at: 0)
    expectVisible("C")
    app.buttons["Resize"].tap()
    let back = NSPredicate { row, _ in (row as! XCUIElement).frame == wide }
    wait(for: [expectation(for: back, evaluatedWith: app.buttons["C"])], timeout: 5)
    app.buttons["C"].tap()
    expectVisible("C", selected: true)
    app.buttons["C"].tap()
    b.tap()
    expect("A,B", at: 0)
    app.buttons["Away"].tap()
    XCTAssertTrue(a.waitForNonExistence(timeout: 5))
    expect("A,B", at: 3200)
    expectVisible("Article 69")
    app.buttons["Top"].tap()
    XCTAssertTrue(a.waitForExistence(timeout: 5))
    a.tap()
    expect("B", at: 0)
  }
}
