import XCTest

final class Observe: XCTestCase {
  func testOptionNames() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let select = app.buttons["Deck"]
    guard select.waitForExistence(timeout: 10) else { return XCTFail(app.debugDescription) }
    select.tap()
    let archived = app.buttons["Archived"]
    guard archived.waitForExistence(timeout: 10) else { return XCTFail(app.debugDescription) }
    XCTAssertTrue(app.buttons["Closed"].isEnabled)
    let menu = XCTAttachment(screenshot: app.screenshot())
    menu.name = "menu"
    menu.lifetime = .keepAlways
    add(menu)
    archived.tap()
    guard app.staticTexts["Deck deck-42"].waitForExistence(timeout: 10) else {
      return XCTFail(app.debugDescription)
    }
    XCTAssertEqual(select.value as? String, "Archived", app.debugDescription)
    select.tap()
    let closed = app.buttons["Closed"]
    guard closed.waitForExistence(timeout: 10) else { return XCTFail(app.debugDescription) }
    XCTAssertFalse(closed.isEnabled)
  }
}
