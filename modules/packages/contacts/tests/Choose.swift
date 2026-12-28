import XCTest

/// Taps the system's picker over the Invite app. The simulator's address book has these people.
final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")

  func shows(_ text: String) {
    XCTAssertTrue(app.staticTexts[text].waitForExistence(timeout: 15), app.debugDescription)
  }
  func choose(_ names: [String], from button: String) {
    app.buttons[button].tap()
    for name in names {
      let row = app.staticTexts[name].firstMatch
      XCTAssertTrue(row.waitForExistence(timeout: 15), app.debugDescription)
      row.tap()
    }
  }

  func testChoose() {
    continueAfterFailure = false
    app.launch()
    XCTAssertTrue(app.buttons["Invite friends"].waitForExistence(timeout: 15), app.debugDescription)

    choose(["Kate Bell", "Anna Haro"], from: "Invite friends")
    app.buttons["Done"].firstMatch.tap()
    shows("2 chosen")
    shows("Kate Bell (555) 564-8583 (415) 555-3695")

    choose(["Kate Bell"], from: "Postal address")
    shows("165 Davis Street Hillsborough CA 94010 US")
    XCTAssertFalse(app.staticTexts["Kate Bell"].exists)

    // The app asked for email alone, so it gets no name and no number.
    choose(["Kate Bell"], from: "Write to one")
    shows("1 chosen")
    let address = app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'kate-bell'"))
    XCTAssertTrue(address.firstMatch.waitForExistence(timeout: 15), app.debugDescription)

    app.buttons["Write to one"].tap()
    let cancel = app.buttons["Cancel"].firstMatch
    XCTAssertTrue(cancel.waitForExistence(timeout: 15), app.debugDescription)
    cancel.tap()
    shows("0 chosen")

    choose(["Kate Bell"], from: "Write to one")
    shows("1 chosen")
    app.buttons["Write to one"].tap()
    XCTAssertTrue(cancel.waitForExistence(timeout: 15), app.debugDescription)
    let bar = app.navigationBars.firstMatch.coordinate(
      withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
    bar.press(forDuration: 0.05, thenDragTo: bar.withOffset(CGVector(dx: 0, dy: 600)))
    shows("0 chosen")
  }
}
