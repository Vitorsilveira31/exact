import XCTest

final class Observe: XCTestCase {
  private var pad: Bool { UIDevice.current.userInterfaceIdiom == .pad }

  @MainActor private func launch(sidebar: Bool) -> XCUIApplication {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "org.exact.tabtargets")
    app.launch()
    if pad {
      XCUIDevice.shared.orientation = .landscapeLeft
      let row = app.cells["Library"]
      let shown = row.waitForExistence(timeout: 3)
      if sidebar != shown { app.buttons[shown ? "ToggleSidebar" : "ToggleSideBar"].tap() }
      XCTAssertTrue(
        sidebar ? row.waitForExistence(timeout: 5) : row.waitForNonExistence(timeout: 5))
    }
    return app
  }

  @MainActor private func tab(_ app: XCUIApplication, _ name: String) -> XCUIElement {
    if !pad { return app.tabBars.buttons[name] }
    return app.cells[name].exists ? app.cells[name] : app.buttons[name].firstMatch
  }

  @MainActor private func hears(
    _ app: XCUIApplication, _ page: String, _ log: String, _ line: UInt = #line
  ) {
    let text = app.staticTexts["log-\(page)"]
    let heard = NSPredicate { _, _ in text.exists && text.label == log }
    let wait = XCTNSPredicateExpectation(predicate: heard, object: nil)
    XCTAssertEqual(
      XCTWaiter.wait(for: [wait], timeout: 5), .completed,
      "\(page) says \(text.exists ? text.label : "nothing") for \(log)", line: line)
  }

  @MainActor func testTabs() {
    defer { XCUIDevice.shared.orientation = .portrait }
    for sidebar in pad ? [false, true] : [false] {
      checkMenus(sidebar)
      checkDrops(sidebar)
    }
  }

  @MainActor private func checkMenus(_ sidebar: Bool) {
    let app = launch(sidebar: sidebar)
    let settings = app.buttons["Settings"]
    func choose(_ log: String, _ line: UInt = #line) {
      XCTAssertTrue(settings.waitForExistence(timeout: 5), "no menu", line: line)
      add(XCTAttachment(screenshot: app.screenshot()))
      settings.tap()
      hears(app, "library", log, line)
    }
    tab(app, "Review").press(forDuration: 1.2)
    choose("start aim-review-true settings")
    tab(app, "Library").press(forDuration: 1.2)
    choose("start aim-review-true settings settings")
    // The menu of a link in the page is its own.
    app.links["Snow"].press(forDuration: 1.2)
    choose("start aim-review-true settings settings settings settings")
    // An action without a menu.
    tab(app, "Stats").press(forDuration: 1.2)
    hears(app, "library", "start aim-review-true settings settings settings settings hear--1")
    XCTAssertFalse(settings.exists)
    if pad {
      tab(app, "Review").rightClick()
      choose(
        "start aim-review-true settings settings settings settings hear--1 aim-review-true settings"
      )
      let before = app.staticTexts["log-library"].label
      tab(app, "Stats").rightClick()
      hears(app, "library", before + " hear-2")
      tab(app, "Stats").tap()
      hears(app, "stats", before + " hear-2 stats")
    }
    app.terminate()
    let again = launch(sidebar: sidebar)
    tab(again, "Review").tap()
    hears(again, "review", "start review")
  }

  @MainActor private func checkDrops(_ sidebar: Bool) {
    func drag(
      _ app: XCUIApplication, to name: String, hold: TimeInterval = 0.2
    ) {
      let end = tab(app, name).coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
      app.links["Rain"].coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).press(
        forDuration: 1, thenDragTo: end, withVelocity: .default,
        thenHoldForDuration: hold)
    }
    var app = launch(sidebar: sidebar)
    drag(app, to: "Review")
    hears(app, "library", "start enter got-c1")
    drag(app, to: "Stats")
    app.buttons["Remove"].tap()
    XCTAssertTrue(tab(app, "Review").waitForNonExistence(timeout: 5))
    let log = app.staticTexts["log-library"].label
    XCTAssertEqual(log.components(separatedBy: "got").count, 2, "a refused drop runs: \(log)")
    app.terminate()

    // Review goes away under the drag, and Stats takes its place. An iPad can open Stats.
    app = launch(sidebar: sidebar)
    app.buttons["Hide"].tap()
    let review = tab(app, "Review")
    drag(app, to: "Review", hold: 1)
    XCTAssertTrue(review.waitForNonExistence(timeout: 5))
    let opened = app.staticTexts["log-stats"].exists
    hears(app, opened ? "stats" : "library", opened ? "start enter stats" : "start enter")
    app.terminate()

    // An iPad opens a tab that a drag rests on, once.
    app = launch(sidebar: sidebar)
    drag(app, to: "Review", hold: 4)
    hears(
      app, pad ? "review" : "library", pad ? "start enter review got-c1" : "start enter got-c1")
    if pad {
      tab(app, "Review").tap()
      hears(app, "review", "start enter review got-c1 review")
    }
  }
}
