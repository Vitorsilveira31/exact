import UIKit
import XCTest

/// This test is another app to iOS, so the system asks before the fixture reads what it copies.
final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
  private let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")

  private func shows(_ id: String, _ text: String, line: UInt = #line) {
    let found = app.staticTexts.matching(
      NSPredicate(format: "identifier == %@ AND label == %@", id, text))
    XCTAssertTrue(
      found.firstMatch.waitForExistence(timeout: 15), "missing \(text)\n\(app.debugDescription)",
      line: line)
  }

  private func paste(_ answer: String, line: UInt = #line) {
    app.buttons["paste"].tap()
    let button = system.alerts.buttons.matching(
      NSPredicate(format: "label == %@", answer)
    ).firstMatch
    XCTAssertTrue(
      button.waitForExistence(timeout: 15),
      "missing \(answer). A simulator on some Macs cannot show this question.\n"
        + "\(system.debugDescription)\n\(app.debugDescription)", line: line)
    button.tap()
  }

  func testPaste() {
    let board = UIPasteboard.general
    board.items = []
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.buttons["paste"].waitForExistence(timeout: 20))
    // Each step changes the status, so a wait cannot end on the last answer.
    // Without text there is nothing to ask.
    app.buttons["paste"].tap()
    shows("status", "No text")

    board.string = "npm run build"
    paste("Don’t Allow Paste")
    shows("status", "Refused")
    shows("code", "PermissionDenied")

    paste("Allow Paste")
    shows("status", "npm run build")

    // Some apps offer a web address only as a URL.
    let link = URL(string: "https://example.org/only")!
    board.setItemProviders(
      [NSItemProvider(object: link as NSURL)], localOnly: false, expirationDate: nil)
    paste("Allow Paste")
    shows("status", "https://example.org/only")

    // iOS would give the address of a copied file, or the contents of a text file, as text.
    let file = FileManager.default.temporaryDirectory.appendingPathComponent("note.txt")
    try! "inside the file".write(to: file, atomically: true, encoding: .utf8)
    board.setItemProviders(
      [NSItemProvider(contentsOf: file)!], localOnly: false, expirationDate: nil)
    app.buttons["paste"].tap()
    shows("status", "No text")

    board.string = String(repeating: "é", count: 1 << 19) + "a"
    paste("Allow Paste")
    shows("status", "Refused")
    shows("code", "error")

    // An app reads its own text without a question.
    app.buttons["copy"].tap()
    app.buttons["paste"].tap()
    shows("status", "https://example.org/a?b=1")

    // The timer finds another app's text, which only a press may ask for.
    board.string = "npm run build"
    app.buttons["later"].tap()
    shows("status", "Refused")
    shows("code", "error")
    XCTAssertFalse(system.alerts.firstMatch.exists, "a timer asked the person")
  }
}
