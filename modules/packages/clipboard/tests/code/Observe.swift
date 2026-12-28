import UIKit
import XCTest

/// This test is another app to iOS. It asks only for the kinds of content, which needs no answer
/// from a person.
final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")

  private func holds(_ text: Bool, within seconds: TimeInterval, line: UInt = #line) {
    let held = XCTNSPredicateExpectation(
      predicate: NSPredicate { _, _ in UIPasteboard.general.hasStrings == text }, object: nil)
    XCTAssertEqual(XCTWaiter.wait(for: [held], timeout: seconds), .completed, line: line)
  }

  func testCode() {
    UIPasteboard.general.items = []
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.buttons["code"].waitForExistence(timeout: 20))
    app.buttons["code"].tap()
    holds(true, within: 1.5)
    Thread.sleep(forTimeInterval: 3)
    XCTAssertFalse(UIPasteboard.general.hasStrings, "the code outlived its expiry")

    // A text without an expiry stays.
    app.buttons["note"].tap()
    holds(true, within: 10)
    Thread.sleep(forTimeInterval: 3)
    XCTAssertTrue(UIPasteboard.general.hasStrings, "the note expired")
  }
}
