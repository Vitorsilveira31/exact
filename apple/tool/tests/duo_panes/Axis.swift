import XCTest

final class Axis: XCTestCase {
  @MainActor func testAxis() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    XCUIDevice.shared.orientation = .portrait
    let play = app.buttons["Play"]
    let count = app.buttons["12 of 40"]
    for (index, state) in ["Reset", "Restore", "Reset"].enumerated() {
      guard app.buttons[state].waitForExistence(timeout: 10) else {
        return XCTFail("Missing \(state) in \(app.debugDescription)")
      }
      XCTAssertTrue(play.isHittable)
      XCTAssertTrue(count.isHittable)
      print("AXIS \(state) \(app.frame) count \(count.frame) play \(play.frame)")
      let shot = XCTAttachment(screenshot: XCUIScreen.main.screenshot())
      shot.name = state
      shot.lifetime = .keepAlways
      add(shot)
      if index < 2 { play.tap() }
    }
  }
}
