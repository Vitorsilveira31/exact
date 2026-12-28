import UIKit
import XCTest

/// This test is another app to iOS, so the system would ask before the fixture reads what it copies.
final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
  private let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
  private var looks = 0

  private func shows(_ id: String, _ text: String, line: UInt = #line) {
    let found = app.staticTexts.matching(
      NSPredicate(format: "identifier == %@ AND label == %@", id, text))
    XCTAssertTrue(
      found.firstMatch.waitForExistence(timeout: 15), "missing \(text)\n\(app.debugDescription)",
      line: line)
  }

  /// Opens the menu, waits for its answer and leaves it open.
  private func menu(offers: Bool, line: UInt = #line) {
    if app.staticTexts["looks"].exists { app.buttons["import"].tap() }
    looks += 1
    app.buttons["import"].tap()
    shows("looks", "Look \(looks)", line: line)
    XCTAssertEqual(app.buttons["paste"].exists, offers, line: line)
    XCTAssertFalse(system.alerts.firstMatch.exists, "the menu asked the person", line: line)
  }

  func testArticle() {
    let board = UIPasteboard.general
    board.items = []
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.buttons["import"].waitForExistence(timeout: 20))
    menu(offers: false)

    board.string = "https://example.org/article"
    menu(offers: true)
    board.string = "Read this again tomorrow"
    menu(offers: false)
    board.string = "example.org/article"
    menu(offers: true)
    let link = URL(string: "https://example.org/article")!
    board.items = [["public.url": link, "public.utf8-plain-text": "The title of the page"]]
    menu(offers: false)
    let file = FileManager.default.temporaryDirectory.appendingPathComponent("note.txt")
    try! link.absoluteString.write(to: file, atomically: true, encoding: .utf8)
    board.setItemProviders(
      [NSItemProvider(contentsOf: file)!], localOnly: false, expirationDate: nil)
    menu(offers: false)
    board.items = [["public.png": Data([1])], ["public.utf8-plain-text": link.absoluteString]]
    menu(offers: true)
    // Some apps copy a link without text.
    board.setItemProviders(
      [NSItemProvider(object: link as NSURL)], localOnly: false, expirationDate: nil)
    menu(offers: true)
  }
}
