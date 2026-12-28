import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
  let dialogs = DIALOGS

  @MainActor private func shows(_ element: XCUIElement, _ what: String) {
    XCTAssertTrue(
      element.waitForExistence(timeout: 5) && element.isHittable, "\(what)\n\(app.debugDescription)"
    )
  }
  @MainActor private func once(_ button: String, after owner: String) {
    let expected = [owner, button]
    let buttons = app.buttons.matching(NSPredicate(format: "label IN %@", expected))
    XCTAssertEqual(buttons.allElementsBoundByIndex.map(\.label), expected, app.debugDescription)
  }
  @MainActor private func hides(_ element: XCUIElement, _ what: String) {
    XCTAssertTrue(element.waitForNonExistence(timeout: 5), "\(what)\n\(app.debugDescription)")
  }

  /// Where a button is after a turn to landscape, and after the turn back.
  @MainActor private func turned(_ button: XCUIElement) -> [CGPoint] {
    let window = app.windows.firstMatch
    return [UIDeviceOrientation.landscapeLeft, .portrait].map { side in
      XCUIDevice.shared.orientation = side
      let turn = XCTNSPredicateExpectation(
        predicate: NSPredicate { _, _ in
          (window.frame.width > window.frame.height) == (side == .landscapeLeft)
        }, object: nil)
      wait(for: [turn], timeout: 10)
      return CGPoint(x: button.frame.minX.rounded(), y: button.frame.maxY.rounded())
    }
  }

  @MainActor private func openDialog() {
    let (undo, restore) = (app.buttons["Undo"], app.buttons["Restore"])
    let places = turned(app.buttons["Hide"])
    once("Undo", after: "Details")
    XCTAssertEqual(
      app.descendants(matching: .any).matching(identifier: "saved").count, 1,
      app.debugDescription)
    app.buttons["Settings"].tap()
    shows(app.staticTexts["Restored 0"], "the dialog")
    hides(undo, "the page's banner behind the dialog")
    XCTAssertFalse(app.buttons["Save"].exists, "the page behind the dialog")
    app.buttons["Reset"].tap()
    shows(restore, "the banner in the dialog")
    once("Restore", after: "Close")
    XCTAssertFalse(app.staticTexts["Reset notice"].exists, app.debugDescription)
    XCTAssertEqual(turned(restore), places, "both banners have the same place in the document")
    XCTAssertFalse(app.buttons["Save"].exists, "the page behind the dialog's banner")
    app.staticTexts["Settings were reset"].tap()
    shows(app.staticTexts["Restored 0"], "the dialog after a tap on its banner")
    // The first key belongs to the page's banner, which the dialog covers.
    app.typeKey("u", modifierFlags: .command)
    app.typeKey("r", modifierFlags: .command)
    shows(app.staticTexts["Restored 1"], "the key of the banner's button")
    restore.tap()
    shows(app.staticTexts["Restored 2"], "the press of the button over the dialog")
    app.buttons["Close"].tap()
    shows(undo, "the page's banner after the dialog")
    hides(restore, "the banner of a closed dialog")
    shows(app.staticTexts["Undone 1, restored 2"], "the key of a button behind the dialog")

    app.buttons["Settings"].tap()
    shows(app.staticTexts["Restored 2"], "the dialog again")
    XCTAssertFalse(restore.exists, "a banner that closed with its dialog")
    app.buttons["Reset"].tap()
    shows(restore, "the banner again")
    app.buttons["Close"].tap()
    shows(undo, "the page's banner again")
  }

  @MainActor private func checkFaults() {
    app.launchArguments = ["--applier-seed", "banner-hidden-over-dialog"]
    app.launch()
    app.buttons["Settings"].tap()
    app.buttons["Reset"].tap()
    shows(app.buttons["Close"], "the dialog with its banner left out")
    XCTAssertFalse(app.buttons["Restore"].exists)

    app.launchArguments = [
      "--observe-status", "LOG_TOKEN-repeat", "--applier-seed", "banner-repeats-announcement",
    ]
    app.launch()
    app.buttons["Save"].tap()
    shows(app.buttons["Undo"], "the open banner")
    app.buttons["Show again"].tap()
    app.buttons["Undo"].tap()
    shows(app.staticTexts["Undone 1, restored 0"], "the banner after another show request")
  }

  @MainActor func testBanner() {
    continueAfterFailure = false
    app.launchArguments = ["--observe-status", "LOG_TOKEN"]
    app.launch()
    let undo = app.buttons["Undo"]
    shows(app.buttons["Save"], "the page")
    XCTAssertFalse(undo.exists || app.buttons["Restore"].exists, "a closed banner")

    app.buttons["Save"].tap()
    shows(undo, "the banner over the page")
    shows(app.staticTexts["Card saved"], "its text")
    shows(app.buttons["Details"], "the page beside its banner")
    app.buttons["Save"].tap()
    if dialogs { app.buttons["Show again"].tap() }
    undo.tap()
    shows(app.staticTexts["Undone 1, restored 0"], "the press of the banner's button")
    if dialogs { openDialog() }

    app.buttons["Hide"].tap()
    hides(undo, "a hidden banner")

    if dialogs {
      app.buttons["Sync"].tap()
      let label = app.staticTexts["Up to date"]
      shows(label, "the label of a banner without children")
      XCTAssertEqual(app.staticTexts.matching(identifier: "Up to date").count, 1)
      app.buttons["Sync"].tap()
      hides(label, "the hidden status")
    }
    app.buttons["Details"].tap()
    shows(app.staticTexts["Every detail"], "an automatic popover")
    if dialogs { checkFaults() }
  }
}
