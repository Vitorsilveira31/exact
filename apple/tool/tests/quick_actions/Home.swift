import XCTest

final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
  private let home = XCUIApplication(bundleIdentifier: "com.apple.springboard")

  override func setUp() { continueAfterFailure = false }

  @MainActor private func launch() {
    app.launch()
    // The app opens at the page that it left in the background.
    let back = app.navigationBars.buttons["BackButton"]
    for _ in 0..<4 {
      if app.staticTexts["Cards 0."].waitForExistence(timeout: 1) || !back.exists { break }
      back.tap()
    }
    shows("Cards 0.")
    let common = NSPredicate(format: "label CONTAINS 'Common'")
    XCTAssertTrue(app.buttons.matching(common).firstMatch.waitForExistence(timeout: 20))
  }

  @MainActor private func menu() {
    XCUIDevice.shared.press(.home)
    XCUIDevice.shared.press(.home)
    let icon = home.icons["Quick Actions"]
    XCTAssertTrue(icon.waitForExistence(timeout: 20))
    for _ in 0..<5 where !icon.isHittable { home.swipeLeft() }
    icon.press(forDuration: 1.5)
    XCTAssertTrue(row("New Deck").waitForExistence(timeout: 20), home.debugDescription)
  }

  @MainActor private func row(_ title: String, _ subtitle: String = "") -> XCUIElement {
    var named = NSPredicate(format: "label BEGINSWITH %@", title)
    if !subtitle.isEmpty {
      let second = NSPredicate(format: "label CONTAINS %@", subtitle)
      named = NSCompoundPredicate(andPredicateWithSubpredicates: [named, second])
    }
    return home.buttons.matching(named).firstMatch
  }

  @MainActor private func shows(_ text: String, line: UInt = #line) {
    XCTAssertTrue(
      app.staticTexts[text].waitForExistence(timeout: 20), "\(text) \(app.debugDescription)",
      line: line)
  }

  @MainActor func testWarm() {
    launch()
    menu()
    XCTAssertTrue(row("Review").label.contains("3 due"), row("Review").label)
    XCTAssertFalse(row("Settings").exists || row("Sync").exists)
    row("Add Card", "Common").tap()
    shows("Cards 1.")
    // The page that owns the button lies beneath another one.
    app.descendants(matching: .any)["Kanji"].firstMatch.tap()
    shows("At deck.")
    menu()
    XCTAssertTrue(row("Review").label.contains("4 due"), row("Review").label)
    row("Add Card", "Common").tap()
    shows("Cards 2.")
    menu()
    row("Review").tap()
    shows("At review.")
    app.navigationBars.buttons.firstMatch.tap()
    app.buttons["Finish"].tap()
    XCTAssertTrue(app.buttons["Review, 5 due"].waitForNonExistence(timeout: 20))
    menu()
    XCTAssertFalse(row("Review").exists)
    row("New Deck").tap()
    shows("At deck.")
  }

  @MainActor func testCold() {
    launch()
    // The rare card's button is there first and has the same title.
    for (title, subtitle, text) in [
      ("Add Card", "Common", "Cards 1."), ("Add Card", "Rare", "Rare 1."),
      ("Review", "", "At review."), ("New Deck", "", "At deck."),
    ] {
      menu()
      XCTAssertTrue(row(title, subtitle).exists, title)
      app.terminate()
      row(title, subtitle).tap()
      XCTAssertTrue(app.wait(for: .runningForeground, timeout: 20))
      shows(text)
      if title == "Add Card" { shows(subtitle == "Rare" ? "Cards 0." : "Rare 0.") }
    }
  }
}
