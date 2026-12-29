import XCTest

final class Observe: XCTestCase {
  @MainActor func testAccount() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "org.exact.sidebar")
    if #available(iOS 27, *) { XCUIDevice.shared.press(.home) }
    app.launch()
    let account = app.buttons["Account"]
    let profile = app.staticTexts["Profile"]
    if UIDevice.current.userInterfaceIdiom == .phone {
      XCTAssertTrue(app.tabBars.buttons["Library"].waitForExistence(timeout: 5))
      XCTAssertFalse(account.exists || profile.exists || app.textFields["Name"].exists)
      app.typeKey("j", modifierFlags: .command)
      app.buttons["Refresh"].tap()
      let shortcut = app.descendants(matching: .any)["Bird calls"]
      XCTAssertTrue(shortcut.waitForExistence(timeout: 5), app.debugDescription)
      XCTAssertTrue(app.staticTexts["Opened 0"].exists)
      XCTAssertFalse(account.exists || profile.exists || app.staticTexts["Synced"].exists)
      return checkDialog(app)
    }
    let library = app.cells["Library"]
    if !library.exists { app.buttons["ToggleSideBar"].tap() }
    XCTAssertTrue(library.waitForExistence(timeout: 5))
    XCTAssertTrue(account.waitForExistence(timeout: 5), app.debugDescription)
    XCTAssertTrue(account.isHittable && profile.isHittable, app.debugDescription)
    XCTAssertLessThanOrEqual(profile.frame.maxY, library.frame.minY)
    XCTAssertEqual(app.buttons.matching(identifier: "Account").count, 1)
    XCTAssertEqual(app.staticTexts.matching(identifier: "Profile").count, 1)
    let name = app.textFields["Name"]
    name.tap()
    XCTAssertTrue(app.staticTexts["Editing"].waitForExistence(timeout: 5))
    app.buttons["ToggleSidebar"].tap()
    XCTAssertTrue(app.staticTexts["Idle"].waitForExistence(timeout: 5))
    XCTAssertFalse(name.exists)
    checkDialog(app)
    app.buttons["ToggleSideBar"].tap()
    XCTAssertTrue(account.waitForExistence(timeout: 5))
    let pinned = account.frame
    let footer = app.staticTexts["Last sync today"]
    let x = account.frame.midX / app.frame.width
    let from = app.coordinate(withNormalizedOffset: CGVector(dx: x, dy: 0.75))
    let to = app.coordinate(withNormalizedOffset: CGVector(dx: x, dy: 0.2))
    for _ in 0..<10 {
      if footer.exists && footer.frame.maxY <= pinned.minY && footer.isHittable { break }
      from.press(forDuration: 0.05, thenDragTo: to)
    }
    let last = app.cells["Deck 39"]
    XCTAssertEqual(app.staticTexts.matching(identifier: "Last sync today").count, 1)
    XCTAssertTrue(last.isHittable && footer.isHittable, app.debugDescription)
    XCTAssertLessThanOrEqual(last.frame.maxY, footer.frame.minY)
    XCTAssertLessThanOrEqual(footer.frame.maxY, account.frame.minY)
    XCTAssertEqual(pinned, account.frame)
    XCTAssertFalse(profile.exists && profile.isHittable)
    account.tap()
    XCTAssertTrue(app.staticTexts["Opened 1"].waitForExistence(timeout: 5))
    XCTAssertEqual(account.frame.minY, pinned.minY - 40, accuracy: 1)
    app.typeKey("j", modifierFlags: .command)
    XCTAssertTrue(app.staticTexts["Opened 2"].waitForExistence(timeout: 5))
    app.buttons["ToggleSidebar"].tap()
    XCTAssertTrue(app.buttons["Library"].waitForExistence(timeout: 5))
    XCTAssertTrue(account.waitForNonExistence(timeout: 5))
    XCTAssertFalse(footer.exists || profile.exists)
    app.typeKey("j", modifierFlags: .command)
    app.buttons["Refresh"].tap()
    app.buttons["ToggleSideBar"].tap()
    XCTAssertTrue(account.waitForExistence(timeout: 5))
    XCTAssertTrue(app.staticTexts["Opened 2"].exists)
    let synced = app.staticTexts["Synced"]
    for _ in 0..<10 {
      if synced.exists && synced.isHittable { break }
      from.press(forDuration: 0.05, thenDragTo: to)
    }
    XCTAssertTrue(synced.isHittable)
    XCTAssertLessThanOrEqual(synced.frame.maxY, account.frame.minY)
  }

  @MainActor private func checkDialog(_ app: XCUIApplication) {
    app.buttons["Details"].tap()
    let done = app.buttons["Done"]
    XCTAssertTrue(done.waitForExistence(timeout: 5), app.debugDescription)
    app.typeKey("k", modifierFlags: .command)
    XCTAssertTrue(done.waitForNonExistence(timeout: 5))
  }
}
