import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "org.exact.canvas-keys")

  @MainActor func starting(_ prefix: String) -> XCUIElement {
    app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
  }

  @MainActor func expect(_ label: String, line: UInt = #line) {
    let prefix = String(label.prefix { $0 != " " })
    let shown = app.staticTexts[label].waitForExistence(timeout: 5)
    XCTAssertTrue(shown, "wanted \(label), read \(starting(prefix).label)", line: line)
  }

  @MainActor func point(_ id: String) -> XCUICoordinate {
    app.descendants(matching: .any)[id].firstMatch
      .coordinate(withNormalizedOffset: CGVector(dx: 0.3, dy: 0.5))
  }

  @MainActor override func setUp() async throws {
    continueAfterFailure = false
    app.launch()
    XCTAssertTrue(app.buttons["Enter"].waitForExistence(timeout: 10), app.debugDescription)
  }

  @MainActor func press(_ keys: String...) {
    for key in keys { app.typeKey(key, modifierFlags: []) }
  }

  @MainActor func testHardwareKeys() {
    press("z")
    point("terminal").tap()
    XCTAssertFalse(app.keyboards.firstMatch.isHittable)
    press("l", "s")
    app.typeKey("c", modifierFlags: .control)
    press("\n")
    for key in [XCUIKeyboardKey.tab, .upArrow] { app.typeKey(key, modifierFlags: []) }
    expect("Log l|s|Control|c|Enter|Tab|ArrowUp|")
    app.buttons["Clear"].tap()
    app.typeText("fast typing 12345")
    expect("Log f|a|s|t| |t|y|p|i|n|g| |1|2|3|4|5|")
    app.buttons["Clear"].tap()
    point("box").tap()
    press("x", "y")
    expect("Box x|y|")
    point("stepper").tap()
    app.typeKey(XCUIKeyboardKey.upArrow, modifierFlags: [])
    expect("Box x|y|ArrowUp|")
    expect("Log")
    // An element that hears only the release takes the focus as well.
    point("release-box").tap()
    press("b")
    expect("Up b|")
    point("release-canvas").tap()
    press("c")
    expect("Up b|c|")
    // A focused canvas leaves a shake to the button with Command-Z.
    point("terminal").tap()
    press("q")
    expect("Log q|")
    CFNotificationCenterPostNotification(
      CFNotificationCenterGetDarwinNotifyCenter(),
      CFNotificationName("com.apple.UIKit.SimulatorShake" as CFString), nil, nil, true)
    XCTAssertTrue(app.alerts["Clear"].waitForExistence(timeout: 5), app.debugDescription)
    app.alerts.buttons["Undo"].tap()
    expect("Log")
  }

  @MainActor func testSoftwareKeys() {
    app.buttons["Enter"].tap()
    // Until a key arrives, a simulator can hold its software keyboard below the screen.
    press("s")
    app.typeText("\u{8}")
    expect("Log s|Backspace|")
    app.buttons["Clear"].tap()
    app.buttons["Keyboard"].tap()
    let keyboard = app.keyboards.firstMatch
    XCTAssertTrue(keyboard.waitForExistence(timeout: 5))
    keyboard.keys["delete"].tap()
    for key in ["t", "e", "h", "space"] { keyboard.keys[key].tap() }
    keyboard.buttons["Return"].tap()
    expect("Log Backspace|t|e|h| |Enter|")
    app.buttons["Clear"].tap()
    keyboard.keys["delete"].press(forDuration: 3)
    let held = starting("Log").label.dropFirst(4).split(separator: "|")
    XCTAssertGreaterThan(held.count, 5)
    XCTAssertEqual(Set(held), ["Backspace"])
    app.buttons["Keyboard"].tap()
    XCTAssertTrue(keyboard.waitForNonExistence(timeout: 5))
    app.buttons["Clear"].tap()
    press("k")
    expect("Log k|")
    app.buttons["Leave"].tap()
    press("n")
    expect("Log k|")
  }

  @MainActor func testFieldBesideCanvas() {
    point("terminal").tap()
    press("a")
    let field = app.textFields["Field"]
    field.tap()
    field.typeText("hello")
    field.typeText("\u{8}")
    expect("Draft hell")
    expect("Log a|")
    app.buttons["Enter"].tap()
    press("b")
    expect("Log a|b|")
    expect("Draft hell")
  }

  @MainActor func testFocusCommands() {
    app.buttons["Enter"].tap()
    press("a")
    for refused in ["Hidden", "Covered"] {
      app.buttons[refused].tap()
      press("b")
    }
    expect("Log a|b|b|")
    expect("Box")
    app.buttons["Write"].tap()
    press("7")
    expect("Draft 7")
    app.buttons["Leave"].tap()
    press("n")
    expect("Draft 7")
    expect("Log a|b|b|")
  }

  // A person would type into a picture that is out of sight.
  @MainActor func testClosedSectionGivesUpKeyboard() {
    point("inner").tap()
    press("s")
    let keyboard = app.keyboards.firstMatch
    XCTAssertTrue(keyboard.waitForExistence(timeout: 5))
    app.buttons["Section"].tap()
    XCTAssertTrue(keyboard.waitForNonExistence(timeout: 5))
    press("x")
    expect("Log s|")
  }

  // This app has no field, so only the canvas can make the page shorter.
  @MainActor func testPageEndsAboveKeyboard() {
    let canvas = app.descendants(matching: .any)["terminal"].firstMatch
    let whole = canvas.frame
    app.buttons["Enter"].tap()
    let keyboard = app.keyboards.firstMatch
    // As above, the first key brings the software keyboard onto the screen.
    press("s")
    XCTAssertTrue(keyboard.waitForExistence(timeout: 5))
    keyboard.keys["t"].tap()
    expect("Log s|t|")
    let above = NSPredicate { _, _ in canvas.frame.maxY <= keyboard.frame.minY }
    let settled = XCTNSPredicateExpectation(predicate: above, object: nil)
    let result = XCTWaiter().wait(for: [settled], timeout: 5)
    XCTAssertEqual(result, .completed, "\(whole) \(canvas.frame) \(keyboard.frame)")
    XCTAssertGreaterThan(canvas.frame.height, 100)
  }
}
