import XCTest

final class Observe: XCTestCase {
  @MainActor func testFocusPairs() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    continueAfterFailure = false
    app.launch()
    defer { app.terminate() }
    func tap(_ label: String) {
      app.descendants(matching: .any)[label].firstMatch
        .coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).tap()
    }
    var page = app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'Log:'")).firstMatch
    XCTAssertTrue(page.waitForExistence(timeout: 10), app.debugDescription)
    var log = "Log:"
    func hear(_ events: String, _ label: String, line: UInt = #line) {
      log += events
      let shown = page.wait(for: \.label, toEqual: log, timeout: 5)
      XCTAssertTrue(shown, "\(label): wanted \(log), read \(page.label)", line: line)
    }
    tap("First")
    hear(" +first<none", "the first focus")
    tap("Second")
    hear(" -first>second+ +second<first+", "a move inside")
    tap("Outside")
    hear(" -second>outside", "a move out")
    tap("First")
    hear(" +first<outside", "a move in")
    tap("Pad")
    hear(" -first>pad", "a move to a box")
    app.typeKey("k", modifierFlags: [])
    hear(" k", "a key in the box")
    tap("First")
    hear(" +first<pad", "a move from a box")
    // The field keeps the focus while the app is in the background.
    XCUIDevice.shared.press(.home)
    XCTAssertTrue(app.wait(for: .runningBackground, timeout: 10))
    app.activate()
    XCTAssertTrue(app.wait(for: .runningForeground, timeout: 10))
    tap("End")
    hear(" -first>none", "blur()")
    tap("Name")
    tap("City")
    app.typeText("Oslo")
    XCTAssertTrue(app.staticTexts["Popup open"].exists, "a move inside closed the popup")
    tap("Outside")
    XCTAssertTrue(app.staticTexts["Popup closed"].waitForExistence(timeout: 5))
    hear("", "the popup")
    tap("Via pad")
    hear(" +first<pad", "an unobserved move through a key box")
    tap("Outside")
    hear(" -first>outside", "leaving the field")
    tap("Reset")
    hear(" +first<none", "a new visit after explicit blur")
    tap("Fullscreen")
    log = "Edit:"
    page = app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'Edit:'")).firstMatch
    XCTAssertTrue(page.waitForExistence(timeout: 5))
    tap("Line")
    app.typeText("a")
    tap("Area")
    hear(" <none a >area+ <line+", "a changed line")
    app.typeText("b")
    tap("Keys")
    hear(" b >keys+", "a changed text area in a fullscreen route")
    tap("Line")
    hear(" <keys+", "a move from a fullscreen box")
  }
}
