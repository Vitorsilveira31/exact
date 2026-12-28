import UIKit
import XCTest

/// This test is another app to iOS.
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

  /// Copies with a button, and looks at the forms from here. iOS lets a test see no content.
  private func copy(_ id: String, _ forms: Set<String>, line: UInt = #line) {
    let board = UIPasteboard.general
    let before = board.changeCount
    // iOS adds these to HTML.
    let own: Set = ["com.apple.flat-rtfd", "public.rtf"]
    app.buttons[id].tap()
    let copied = XCTNSPredicateExpectation(
      predicate: NSPredicate { _, _ in
        board.changeCount != before && Set(board.types).subtracting(own) == forms
      }, object: nil)
    XCTAssertEqual(
      XCTWaiter.wait(for: [copied], timeout: 15), .completed, "\(id): \(board.types)", line: line)
  }

  func testCopies() {
    UIPasteboard.general.items = []
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.buttons["styled"].waitForExistence(timeout: 20))
    shows("offered", "nothing")
    copy("styled", ["public.html", "public.utf8-plain-text"])
    shows("copied", "<b>Tea</b> at six")
    shows("offered", "text html")
    copy("address", ["public.url", "public.url-name", "public.utf8-plain-text"])
    shows("offered", "text url")
    copy("bare", ["public.url", "public.utf8-plain-text"])
    copy("derived", ["public.html", "public.utf8-plain-text"])
    shows("copied", "<b>Tea</b> at five")
  }

  /// The person copies in another app, and comes back.
  private func holds(_ items: [[String: Any]], _ expected: String, line: UInt = #line) {
    XCUIDevice.shared.press(.home)
    // iOS can suspend the app before a wait sees it in the background.
    let left = XCTNSPredicateExpectation(
      predicate: NSPredicate { [app] _, _ in app.state != .runningForeground }, object: nil)
    XCTAssertEqual(XCTWaiter.wait(for: [left], timeout: 15), .completed, line: line)
    UIPasteboard.general.items = items
    app.activate()
    shows("offered", expected, line: line)
    XCTAssertFalse(system.alerts.firstMatch.exists, "the page asked the person", line: line)
  }

  func testKinds() {
    UIPasteboard.general.items = []
    app.launch()
    defer { app.terminate() }
    shows("offered", "nothing")
    let link = URL(string: "https://example.org")!
    let picture = UIGraphicsImageRenderer(size: CGSize(width: 1, height: 1)).pngData { _ in }
    holds([["public.utf8-plain-text": "words"]], "text")
    holds([["public.utf8-plain-text": "words", "public.html": "<b>words</b>"]], "text html")
    holds([["public.url": link, "public.utf8-plain-text": "words"]], "text url")
    holds([["public.png": picture]], "image")
    let file: [String: Any] = [
      "public.file-url": URL(fileURLWithPath: "/tmp/note.txt"),
      "public.utf8-plain-text": "note.txt",
    ]
    holds([file], "url")
    holds([file, ["public.png": picture]], "url image")
    holds([file, ["public.utf8-plain-text": "words"]], "text url")
    holds([], "nothing")
    holds([["public.url": link]], "text url")
  }
}
