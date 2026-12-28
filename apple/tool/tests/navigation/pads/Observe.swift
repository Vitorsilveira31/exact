import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")

  @MainActor func post(_ name: String) {
    CFNotificationCenterPostNotification(
      CFNotificationCenterGetDarwinNotifyCenter(), CFNotificationName(name as CFString), nil, nil,
      true)
  }

  @MainActor func press(_ button: String) { post("org.exact.pads.\(button)") }

  @MainActor func expect(_ label: String, line: UInt = #line) {
    XCTAssertTrue(
      app.staticTexts[label].waitForExistence(timeout: 5), app.debugDescription, line: line)
  }

  @MainActor func testControllerButtons() {
    continueAfterFailure = false
    if #available(iOS 27, *) { XCUIDevice.shared.press(.home) }
    app.launch()
    XCTAssertTrue(app.buttons["Connect"].waitForExistence(timeout: 10), app.debugDescription)
    XCTAssertTrue(app.buttons["Connect"].wait(for: \.isEnabled, toEqual: true, timeout: 5))
    app.buttons["Connect"].tap()
    expect("Connected")
    expect("A and B")

    // A disabled button does nothing.
    press("full.Button A")
    press("full.Up")
    XCTAssertTrue(app.buttons["Good"].wait(for: \.isEnabled, toEqual: true, timeout: 5))
    expect("Good 0, again 0")
    press("full.Button A")
    expect("Good 1, again 0")
    press("small.Button X")
    expect("Good 1, again 1")
    press("small.Left")
    expect("Good 1, again 2")
    press("full.Left Shoulder")
    expect("Good 0, again 2")

    // Only the dialog on top hears a button.
    press("hold")
    expect("-GamepadRightShoulder")
    app.buttons["Options"].tap()
    XCTAssertTrue(app.buttons["Next deck"].waitForExistence(timeout: 5), app.debugDescription)
    press("release")
    press("full.Button X")
    press("full.Button A")
    press("full.Button B")
    XCTAssertTrue(app.buttons["Next deck"].waitForNonExistence(timeout: 5), app.debugDescription)
    expect("Decks 1")
    expect("-GamepadRightShoulderU")
    expect("Good 0, again 2")
    press("full.Button A")
    expect("Good 1, again 2")

    // The system's Undo alert covers the page.
    post("com.apple.UIKit.SimulatorShake")
    XCTAssertTrue(app.alerts["Undo"].waitForExistence(timeout: 5), app.debugDescription)
    press("full.Button A")
    app.alerts.buttons["Cancel"].tap()
    XCTAssertTrue(app.alerts.firstMatch.waitForNonExistence(timeout: 5))
    expect("Good 1, again 2")

    app.textFields["Note"].tap()
    XCTAssertTrue(app.keyboards.firstMatch.waitForExistence(timeout: 5), app.debugDescription)
    press("full.Button A")
    XCTAssertFalse(app.staticTexts["Good 2, again 2"].waitForExistence(timeout: 2))
    app.buttons["Reveal"].tap()
    press("full.Disconnect")
    expect("A only")
    press("small.Disconnect")
    expect("No A")
    expect("Good 1, again 2")
  }
}
