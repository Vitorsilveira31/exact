import XCTest

final class Observe: XCTestCase {
  func testLimits() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    let state = app.staticTexts["state"]
    func shows(_ text: String) {
      XCTAssertTrue(
        state.wait(for: \.label, toEqual: text, timeout: 5), "\(state.label), not \(text)")
    }
    let draft = app.textFields["draft"]
    XCTAssertTrue(draft.waitForExistence(timeout: 10))
    draft.tap()
    draft.typeText("abcdef")
    shows("abcd|")
    let long = app.textViews["long"]
    long.tap()
    long.typeText("uvwxyz")
    shows("abcd|uvwx")

    // A person can shorten a longer text that the app assigned. The caret stays at the edit.
    app.buttons["assign"].tap()
    draft.tap()
    shows("abcdef|uvwx")
    app.typeKey(.rightArrow, modifierFlags: .command)
    for _ in 0..<3 { app.typeKey(.leftArrow, modifierFlags: []) }
    app.typeKey(.leftArrow, modifierFlags: .shift)
    draft.typeText("x")
    shows("abdef|uvwx")
    draft.typeText(XCUIKeyboardKey.delete.rawValue)
    shows("adef|uvwx")
  }
}
