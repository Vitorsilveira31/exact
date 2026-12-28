import XCTest

final class Observe: XCTestCase {
  func testButtonStates() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let save = app.buttons["save"]
    let refresh = app.buttons["refresh"]
    let keep = app.navigationBars.buttons["bar"]
    XCTAssertTrue(save.waitForExistence(timeout: 10), app.debugDescription)
    func says(_ step: String, _ values: [String], enabled: Bool) {
      XCTAssertTrue(save.wait(for: \.isEnabled, toEqual: enabled, timeout: 5), step)
      XCTAssertEqual([save, refresh, keep].map(\.label), ["Save", "Refresh", "Keep"], step)
      XCTAssertEqual([save, refresh, keep].map { $0.value as? String ?? "" }, values, step)
    }
    let idle = ["", "", ""]
    says("before", idle, enabled: true)
    let height = save.frame.height
    save.tap()
    says("busy", ["Saving", "In progress", "Storing"], enabled: false)
    XCTAssertEqual(save.frame.height, height, "the spinner changed the height of the button")
    refresh.tap()
    says("the symbols are back", idle, enabled: true)
    save.tap()
    says("busy again", ["Saving", "In progress", "Storing"], enabled: false)
    keep.tap()
    says("a spinner in the bar takes a press", idle, enabled: true)

    let (clear, share) = (app.buttons["clear"], app.buttons["share"])
    func tapAbove(_ button: XCUIElement) {
      button.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0))
        .withOffset(CGVector(dx: 0, dy: -6)).tap()
    }
    XCTAssertEqual(clear.frame.size, CGSize(width: 28, height: 28))
    tapAbove(share)
    tapAbove(clear)
    XCTAssertTrue(app.staticTexts["Cleared 1 Shared 0"].waitForExistence(timeout: 5))
    share.tap()
    XCTAssertTrue(app.staticTexts["Cleared 1 Shared 1"].waitForExistence(timeout: 5))
  }
}
