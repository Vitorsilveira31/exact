import XCTest

final class Observe: XCTestCase {
  func testDisclosure() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let label = app.buttons["label"]
    guard label.waitForExistence(timeout: 10) else { return XCTFail(app.debugDescription) }
    func turns(_ count: Int) {
      let shown = NSPredicate(format: "identifier == 'turns' AND label == %@", "\(count)")
      let text = app.staticTexts.matching(shown).firstMatch
      XCTAssertTrue(text.waitForExistence(timeout: 5), "\(count) turns: \(app.debugDescription)")
    }
    let field = app.textViews["field"]
    XCTAssertEqual(label.label, "Add note")
    XCTAssertFalse(field.exists, "closed content is reachable")

    // The whole row opens it, and the row below moves down.
    let below = app.staticTexts["After"]
    let before = below.frame.minY
    label.coordinate(withNormalizedOffset: CGVector(dx: 0.95, dy: 0.5)).tap()
    turns(1)
    XCTAssertTrue(field.waitForExistence(timeout: 5))
    XCTAssertGreaterThan(below.frame.minY, before + 60)
    field.tap()
    XCTAssertTrue(app.keyboards.firstMatch.waitForExistence(timeout: 5))
    field.typeText("Oat milk")
    XCTAssertEqual(label.label, "Oat milk")

    // Closed content gives up the keyboard, and state opens it with the same text.
    label.tap()
    turns(2)
    XCTAssertTrue(app.keyboards.firstMatch.waitForNonExistence(timeout: 5), "the keyboard stays")
    XCTAssertFalse(field.exists)
    app.buttons["flip"].tap()
    XCTAssertTrue(field.waitForExistence(timeout: 5))
    XCTAssertEqual(field.value as? String, "Oat milk")
    turns(2)

    // A control in the summary keeps its own press.
    let content = app.staticTexts["Content"]
    let agree = app.switches["agree"]
    agree.tap()
    XCTAssertEqual(agree.value as? String, "1", app.debugDescription)
    XCTAssertFalse(content.exists, "the switch opened the section")
    app.staticTexts["Terms"].tap()
    XCTAssertTrue(content.waitForExistence(timeout: 5), app.debugDescription)
  }
}
