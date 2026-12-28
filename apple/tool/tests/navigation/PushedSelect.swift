import XCTest

/// The list that a `select` pushes has no router entry, so the form below keeps its own.
final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
  private var voice: XCUIElement { app.buttons["voice"] }
  private var back: XCUIElement { app.navigationBars.buttons.firstMatch }
  private var list: XCUIElement { app.navigationBars["Voice"] }

  func testPushedSelect() {
    continueAfterFailure = false
    defer { app.terminate() }
    keepsTheForm()
    choosesOnce()
    choosesOnceWhileMoving()
    groupsItsOptions()
    followsItsOptions()
    staysOutOfTheHistory()
    showsItsOwnBar()
    opensInASheet()
  }

  /// With Reduce Motion the list comes and goes without a transition.
  func testPushedSelectWithoutMotion() {
    continueAfterFailure = false
    defer { app.terminate() }
    showsItsOwnBar()
  }

  /// Another tab covers the list, which is still open on the way back.
  func testPushedSelectInATab() {
    continueAfterFailure = false
    defer { app.terminate() }
    app.launch()
    app.buttons["Settings"].firstMatch.tap()
    let row = app.buttons["voice-settings"]
    row.tap()
    XCTAssertTrue(list.waitForExistence(timeout: 5))
    app.buttons["Home"].firstMatch.tap()
    XCTAssertTrue(app.buttons["voice-home"].waitForExistence(timeout: 5))
    XCTAssertFalse(list.exists)
    app.buttons["Settings"].firstMatch.tap()
    XCTAssertTrue(list.waitForExistence(timeout: 5))
    option("Voice 1").tap()
    XCTAssertTrue(list.waitForNonExistence(timeout: 5))
    XCTAssertEqual(row.value as? String, "Voice 1")
  }

  private func start(_ route: String) {
    app.terminate()
    app.launch()
    app.buttons[route].tap()
    shows("Voice 2, changes 0, asked 0")
  }

  private func shows(_ status: String, line: UInt = #line) {
    XCTAssertTrue(app.staticTexts[status].waitForExistence(timeout: 5), status, line: line)
  }

  private func option(_ label: String) -> XCUIElement { app.tables.cells[label].firstMatch }

  private func open(line: UInt = #line) {
    voice.tap()
    XCTAssertTrue(list.waitForExistence(timeout: 5), "the list opens", line: line)
  }

  private func closes(line: UInt = #line) {
    XCTAssertTrue(list.waitForNonExistence(timeout: 5), "the list closes", line: line)
    XCTAssertTrue(voice.isHittable, "the row takes taps again", line: line)
  }

  /// A swipe that stops near the edge before it lifts is cancelled.
  private func swipeBack(cancelled: Bool = false) {
    let edge = app.coordinate(withNormalizedOffset: CGVector(dx: 0.005, dy: 0.5))
    let end = app.coordinate(withNormalizedOffset: CGVector(dx: cancelled ? 0.13 : 0.85, dy: 0.5))
    edge.press(
      forDuration: 0.05, thenDragTo: end, withVelocity: cancelled ? .slow : .default,
      thenHoldForDuration: cancelled ? 0.3 : 0)
  }

  private func keepsTheForm() {
    start("Settings")
    let start = app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.6))
    let end = app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.4))
    start.press(forDuration: 0.1, thenDragTo: end, withVelocity: .slow, thenHoldForDuration: 0.2)
    let place = voice.frame
    open()
    XCTAssertTrue(option("Voice 2").isSelected)
    back.tap()
    closes()
    XCTAssertEqual(voice.frame.minY, place.minY, accuracy: 1)

    open()
    swipeBack(cancelled: true)
    XCTAssertTrue(list.exists)
    XCTAssertTrue(option("Voice 2").isHittable)
    swipeBack()
    closes()
    shows("Voice 2, changes 0, asked 0")
    XCTAssertEqual(voice.frame.minY, place.minY, accuracy: 1)

    // Without the request, the same row opens a menu.
    app.buttons["tone"].tap()
    XCTAssertTrue(app.buttons["Bright"].waitForExistence(timeout: 5))
    XCTAssertTrue(app.navigationBars["Settings"].exists)
    app.buttons["Bright"].tap()

    let note = app.textFields["note"]
    note.tap()
    note.typeText("Slow")
    open()
    back.tap()
    closes()
    XCTAssertEqual(note.value as? String, "Slow")
  }

  private func choosesOnce() {
    start("Settings")
    open()
    XCTAssertFalse(option("Voice 4").isEnabled)
    option("Voice 4").tap()
    XCTAssertTrue(list.exists)
    option("Voice 3").tap()
    closes()
    shows("Voice 3, changes 1, asked 0")

    open()
    XCTAssertTrue(option("Voice 3").isSelected)
    XCTAssertFalse(option("Voice 2").isSelected)
    option("Voice 3").tap()
    closes()
    shows("Voice 3, changes 1, asked 0")

    // The app counts this choice and keeps its voice.
    open()
    option("Voice 5").tap()
    closes()
    shows("Voice 3, changes 2, asked 0")
    open()
    XCTAssertTrue(option("Voice 3").isSelected)

    app.swipeUp(velocity: .fast)
    app.swipeUp(velocity: .fast)
    option("Voice 30").tap()
    closes()
    shows("Voice 30, changes 3, asked 0")
    open()
    XCTAssertTrue(option("Voice 30").isHittable, "the list opens at its choice")
    XCTAssertTrue(option("Voice 30").isSelected)
  }

  /// The first tap opens the list. The others reach its rows while it slides in.
  private func choosesOnceWhileMoving() {
    start("Settings")
    app.buttons["Refuse"].tap()
    voice.tap(withNumberOfTaps: 4, numberOfTouches: 1)
    closes()
    shows("Voice 2, changes 1, asked 0")
  }

  /// The list shows the headings and second lines that the menu shows.
  private func groupsItsOptions() {
    start("Settings")
    app.swipeUp()
    let place = app.buttons["place"]
    place.tap()
    let harbour = option("Harbour, By the water")
    XCTAssertTrue(harbour.waitForExistence(timeout: 5))
    XCTAssertTrue(option("Home").isSelected)
    let heading = NSPredicate(format: "label ==[c] 'Abroad'")
    XCTAssertTrue(app.tables.staticTexts.matching(heading).firstMatch.exists)
    harbour.tap()
    XCTAssertTrue(place.wait(for: \.isHittable, toEqual: true, timeout: 5))
    XCTAssertEqual(place.value as? String, "Harbour")
    place.tap()
    XCTAssertTrue(harbour.waitForExistence(timeout: 5))
    XCTAssertTrue(harbour.isSelected)
    XCTAssertFalse(option("Station").isSelected)
  }

  private func followsItsOptions() {
    start("Settings")
    app.buttons["Replace soon"].tap()
    open()
    XCTAssertTrue(option("Voice 40").waitForExistence(timeout: 8))
    XCTAssertEqual(app.tables.cells.count, 3)
    XCTAssertTrue(option("Voice 2").isSelected)
    option("Voice 41").tap()
    closes()
    shows("Voice 41, changes 1, asked 0")

    app.buttons["Withdraw soon"].tap()
    open()
    XCTAssertTrue(list.waitForNonExistence(timeout: 8), "a list closes with its select")
    shows("Voice 41, changes 1, asked 0")
    XCTAssertFalse(voice.exists)

    start("Settings")
    app.buttons["Freeze soon"].tap()
    open()
    XCTAssertTrue(list.waitForNonExistence(timeout: 8), "a list closes with an inert form")
    shows("Voice 2, changes 0, asked 0")

    // The options can arrive after the list opens.
    start("Settings")
    app.buttons["later"].tap()
    XCTAssertTrue(app.navigationBars["Later"].waitForExistence(timeout: 5))
  }

  /// The menu opens under the finger, so lifting there would choose its first row.
  private func chooseHome() {
    back.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).press(
      forDuration: 1.2,
      thenDragTo: app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.7)))
    XCTAssertTrue(app.buttons["Home"].waitForExistence(timeout: 5))
    XCTAssertFalse(app.navigationBars["Settings"].exists, "the list stays under the menu")
    app.buttons["Home"].tap()
  }

  private func staysOutOfTheHistory() {
    start("Settings")
    open()
    chooseHome()
    XCTAssertTrue(app.buttons["Settings"].waitForExistence(timeout: 5))
    XCTAssertFalse(back.exists)

    // The form asks before Back, so the menu cannot pass it.
    start("Settings")
    app.buttons["Guard"].tap()
    open()
    chooseHome()
    XCTAssertTrue(app.navigationBars["Settings"].waitForExistence(timeout: 5))
    shows("Voice 2, changes 0, asked 0")
    open()
    back.tap()
    closes()
    shows("Voice 2, changes 0, asked 0")
    back.tap()
    shows("Voice 2, changes 0, asked 1")

    // The app pushes a route while the list is open.
    start("Settings")
    app.buttons["Open soon"].tap()
    open()
    XCTAssertTrue(list.waitForNonExistence(timeout: 8))
    shows("Voice 2, changes 0, asked 0")
    swipeBack()
    XCTAssertTrue(app.navigationBars["Settings"].waitForExistence(timeout: 5))
  }

  private func showsItsOwnBar() {
    start("Bare")
    XCTAssertFalse(app.navigationBars.firstMatch.exists)
    let place = voice.frame
    open()
    swipeBack(cancelled: true)
    XCTAssertTrue(back.wait(for: \.isHittable, toEqual: true, timeout: 5))
    back.tap()
    closes()
    XCTAssertFalse(app.navigationBars.firstMatch.exists)
    XCTAssertEqual(voice.frame.minY, place.minY, accuracy: 1)

    open()
    option("Voice 3").tap()
    closes()
    shows("Voice 3, changes 1, asked 0")
    XCTAssertFalse(app.navigationBars.firstMatch.exists)
    XCTAssertEqual(voice.frame.minY, place.minY, accuracy: 1)
  }

  private func opensInASheet() {
    start("Sheet")
    open()
    option("Voice 3").tap()
    closes()
    shows("Voice 3, changes 1, asked 0")
  }
}
