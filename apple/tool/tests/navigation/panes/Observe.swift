import XCTest

final class Observe: XCTestCase {
  @MainActor private func checkNotes(_ app: XCUIApplication) {
    app.launch()
    let row = app.buttons["Row 4"]
    XCTAssertTrue(row.waitForExistence(timeout: 10))
    row.tap()
    let toggle = app.buttons.matching(NSPredicate(format: "label ENDSWITH 'Sidebar'")).firstMatch
    // The third column can be projected before its first page opens.
    XCTAssertTrue(row.isHittable && app.buttons["Notes"].isHittable)
    toggle.tap()
    XCTAssertFalse(row.exists && row.isHittable)
    toggle.tap()
    XCTAssertTrue(row.waitForExistence(timeout: 5))
    app.buttons["Notes"].tap()
    let selection = app.staticTexts["Notes for 4"]
    XCTAssertTrue(selection.waitForExistence(timeout: 5))
    XCTAssertTrue(row.isHittable && app.buttons["Notes"].isHittable)
    app.staticTexts["Note 12"].swipeUp(velocity: .slow)
    let note = app.staticTexts["Note 20"]
    let scrolled = note.frame.minY
    XCTAssertTrue(note.isHittable)
    for hidden in [true, false] {
      XCTAssertTrue(toggle.waitForExistence(timeout: 5))
      toggle.tap()
      let label = hidden ? "Library hidden" : "Library shown"
      XCTAssertTrue(app.staticTexts[label].firstMatch.waitForExistence(timeout: 5))
      XCTAssertEqual(row.exists && row.isHittable, !hidden)
      XCTAssertTrue(selection.isHittable)
      XCTAssertEqual(note.frame.minY, scrolled, accuracy: 1)
    }
  }

  @MainActor func testPanes() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "org.exact.panes")
    let device = XCUIDevice.shared
    device.orientation = .landscapeLeft
    defer { device.orientation = .portrait }
    checkNotes(app)
    app.launch()
    let toggle = app.buttons.matching(NSPredicate(format: "label ENDSWITH 'Sidebar'")).firstMatch
    let row = app.buttons["Row 3"]
    let line = app.staticTexts["Line 20"]

    /// What the app reads is what the person sees.
    func check(library: Bool, _ what: String, line number: UInt = #line) {
      let answer = app.staticTexts[library ? "Library shown" : "Library hidden"]
      XCTAssertTrue(answer.waitForExistence(timeout: 5), "\(what): wrong answer", line: number)
      let uncovered = NSPredicate(format: "isHittable == true")
      wait(for: [expectation(for: uncovered, evaluatedWith: answer)], timeout: 5)
      XCTAssertEqual(row.exists && row.isHittable, library, "\(what): the library", line: number)
      XCTAssertTrue(app.staticTexts["Two columns"].exists, "\(what): collapsed", line: number)
    }

    XCTAssertTrue(row.waitForExistence(timeout: 10))
    row.tap()
    check(library: true, "an article opens")
    XCTAssertTrue(app.staticTexts["Chosen 3"].exists)
    app.staticTexts["Line 12"].swipeUp(velocity: .slow)
    let scrolled = line.frame.minY

    toggle.tap()
    check(library: false, "the button of UIKit hides it")
    XCTAssertEqual(line.frame.minY, scrolled, accuracy: 1, "the article lost its place")
    toggle.tap()
    check(library: true, "the button of UIKit shows it")
    XCTAssertTrue(app.staticTexts["Chosen 3"].exists, "the library lost its choice")

    app.buttons["Hide"].tap()
    check(library: false, "the app hides it")
    app.buttons["Show"].tap()
    check(library: true, "the app shows it")
    XCTAssertTrue(app.staticTexts["Chosen 3"].exists, "the library lost its choice")

    // The library's page hides its own column. The person's choice stays, and waits for the page.
    func away(shown: Bool, _ what: String, line number: UInt = #line) {
      let answer = app.staticTexts[shown ? "Library shown" : "Library hidden"]
      XCTAssertTrue(answer.waitForExistence(timeout: 5), "\(what): wrong answer", line: number)
      let covered = NSPredicate { _, _ in !(row.exists && row.isHittable) }
      wait(for: [expectation(for: covered, evaluatedWith: nil)], timeout: 5)
      XCTAssertTrue(answer.exists, "\(what): the answer changed", line: number)
    }
    app.buttons["Away"].tap()
    away(shown: true, "the page hides its column")
    app.buttons["Away"].tap()
    check(library: true, "the page shows its column")
    app.buttons["Away"].tap()
    app.buttons["Hide"].tap()
    away(shown: false, "the app hides it too")
    app.buttons["Away"].tap()
    check(library: false, "the page alone does not bring it back")
    app.buttons["Show"].tap()
    check(library: true, "the app shows it after both")
    XCTAssertTrue(app.staticTexts["Chosen 3"].exists, "the library lost its choice")

    // UIKit starts a swipe with the library over the article. Once it ends, both are uncovered.
    for swipe in 1...2 {
      app.buttons["Hide"].tap()
      check(library: false, "the app hides it before swipe \(swipe)")
      let height = CGFloat(0.6)
      app.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: height)).press(
        forDuration: 0.05,
        thenDragTo: app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: height)))
      check(library: true, "swipe \(swipe) from the edge")
    }

    // A turn keeps the choice, and a launch in portrait shows both columns.
    device.orientation = .portrait
    check(library: true, "a turn to portrait")
    toggle.tap()
    check(library: false, "the button in portrait")
    device.orientation = .landscapeLeft
    check(library: false, "a turn to landscape")
    device.orientation = .portrait
    app.terminate()
    app.launch()
    XCTAssertTrue(row.waitForExistence(timeout: 10))
    row.tap()
    check(library: true, "a launch in portrait")
    app.buttons["Hide"].tap()
    check(library: false, "the app hides it in portrait")
    toggle.tap()
    check(library: true, "the button shows it in portrait")
  }
}
