import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")

  @MainActor override func setUp() async throws {
    continueAfterFailure = false
    launch()
  }

  @MainActor func launch() {
    if #available(iOS 27, *) { XCUIDevice.shared.press(.home) }
    app.launch()
    XCTAssertTrue(app.buttons["Grade"].waitForExistence(timeout: 10), app.debugDescription)
  }

  @MainActor func expect(_ label: String, line: UInt = #line) {
    XCTAssertTrue(
      app.staticTexts[label].waitForExistence(timeout: 5), app.debugDescription, line: line)
  }

  /// UIKit takes this notification for a shake of a simulated device.
  @MainActor func shake(_ title: String?, line: UInt = #line) {
    CFNotificationCenterPostNotification(
      CFNotificationCenterGetDarwinNotifyCenter(),
      CFNotificationName("com.apple.UIKit.SimulatorShake" as CFString), nil, nil, true)
    guard let title else {
      return XCTAssertFalse(app.alerts.firstMatch.waitForExistence(timeout: 2), line: line)
    }
    XCTAssertTrue(app.alerts[title].waitForExistence(timeout: 5), app.debugDescription, line: line)
  }

  @MainActor func answer(_ button: String) {
    app.alerts.buttons[button].tap()
    XCTAssertTrue(app.alerts.firstMatch.waitForNonExistence(timeout: 5))
  }

  @MainActor func testShake() {
    shake(nil)
    for _ in 0..<2 { app.buttons["Grade"].tap() }
    shake("Undo last grade")
    answer("Cancel")
    expect("Score 2")
    shake("Undo last grade")
    answer("Undo")
    expect("Score 1")
    shake("Undo last grade")
    answer("Grade again")
    expect("Score 2")
    // The field undoes its own typing.
    app.textFields["Answer"].tap()
    app.typeText("ab")
    shake("Undo Typing")
    answer("Undo")
    expect("Score 2")
  }

  @MainActor func testShakeInDialog() {
    app.buttons["Grade"].tap()
    app.buttons["Cards"].tap()
    expect("Cards 1")
    shake("Undo card")
    answer("Undo")
    expect("Cards 0")
    // The grade below the dialog is out of reach.
    shake(nil)
    app.buttons["Close"].tap()
    shake("Undo last grade")
  }

  // An open banner hears its own keys and leaves the page in use.
  @MainActor func testBanner() {
    app.typeKey("j", modifierFlags: .command)
    for _ in 0..<2 { app.buttons["Grade"].tap() }
    app.typeKey("k", modifierFlags: .command)
    expect("Score 2")
    expect("Shown 0")
    app.buttons["Tip"].tap()
    app.typeKey("k", modifierFlags: .command)
    expect("Shown 1")
    app.typeKey("z", modifierFlags: .command)
    expect("Score 1")
    app.buttons["Cards"].tap()
    app.typeKey("k", modifierFlags: .command)
    app.buttons["Close"].tap()
    expect("Shown 1")
    shake("Undo last grade")
    answer("Undo")
    expect("Score 0")
  }

  // A text selection is a first responder, and a fullscreen route covers the first page.
  @MainActor func testShakeOnRoute() {
    app.typeKey("j", modifierFlags: .command)
    for _ in 0..<3 { app.buttons["Grade"].tap() }
    app.buttons["Review"].tap()
    expect("Review 3")
    shake("Undo review")
    answer("Undo")
    expect("Review 2")
    app.staticTexts["Photosynthesis"].coordinate(withNormalizedOffset: CGVector(dx: 0.1, dy: 0.5))
      .press(forDuration: 1)
    XCTAssertTrue(app.menuItems["Copy"].waitForExistence(timeout: 5), app.debugDescription)
    shake("Undo review")
    answer("Undo")
    expect("Review 1")
    app.typeKey("z", modifierFlags: .command)
    expect("Review 0")
    // The next launch opens the route that this one leaves open.
    app.buttons["Back"].tap()
    expect("Score 0")
  }

  // SpringBoard draws the menu bar of an iPad.
  @MainActor func testEditMenu() {
    guard #available(iOS 27, *), UIDevice.current.userInterfaceIdiom == .pad else { return }
    let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    func choose(_ title: String) {
      if !system.statusBars.buttons["Edit"].exists {
        system.statusBars.staticTexts["Shortcuts"].tap()
      }
      system.statusBars.buttons["Edit"].tap()
      let row = system.collectionViews.buttons
        .matching(NSPredicate(format: "label BEGINSWITH %@", title)).firstMatch
      XCTAssertTrue(row.waitForExistence(timeout: 5), system.debugDescription)
      row.tap()
    }
    for _ in 0..<2 { app.buttons["Grade"].tap() }
    choose("Undo last grade")
    expect("Score 1")
    choose("Grade again")
    expect("Score 2")
  }

  @MainActor func testKeys() {
    // XCTest loses the first chord that it sends to an app it launched before.
    app.typeKey("j", modifierFlags: .command)
    for _ in 0..<2 { app.buttons["Grade"].tap() }
    app.typeKey("z", modifierFlags: .command)
    expect("Score 1")
    app.typeKey("z", modifierFlags: [.command, .shift])
    expect("Score 2")
    app.textFields["Answer"].tap()
    app.typeText("ab")
    app.typeKey("z", modifierFlags: .command)
    XCTAssertNotEqual(app.textFields["Answer"].value as? String, "ab")
    expect("Score 2")
    app.typeKey("\n", modifierFlags: [])
    // The dialog hears the chord. The grade below it is out of reach.
    app.buttons["Cards"].tap()
    expect("Cards 1")
    for _ in 0..<2 {
      app.typeKey("z", modifierFlags: .command)
      expect("Cards 0")
    }
    app.buttons["Close"].tap()
    expect("Score 2")
  }

  // A bare key presses the button before the page scrolls, and types in a field.
  @MainActor func testBareKeys() {
    let top = app.staticTexts["Top"].frame.minY
    let keys = [XCUIKeyboardKey.downArrow.rawValue, " ", "\n"]
    for (index, key) in keys.enumerated() {
      app.typeKey(key, modifierFlags: [])
      expect("Shown \(index + 1)")
    }
    app.typeKey(keys[0], modifierFlags: [])
    XCTAssertEqual(app.staticTexts["Top"].frame.minY, top)
    app.terminate()
    launch()
    let field = app.textFields["Answer"]
    field.tap()
    app.typeText("a")
    for key in keys { app.typeKey(key, modifierFlags: []) }
    expect("Shown 0")
    XCTAssertEqual((field.value as? String)?.lowercased(), "a ")
  }
}
