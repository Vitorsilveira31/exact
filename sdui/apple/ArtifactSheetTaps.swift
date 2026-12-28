import XCTest

/// Taps the document that `ArtifactSheetTests.swift` opens for it, as a person does.
final class Observe: XCTestCase {
  func testTaps() {
    let app = XCUIApplication(bundleIdentifier: "com.exact.artifactsheet")
    app.launchArguments = ["taps"]
    app.launch()
    let button = app.webViews.staticTexts["Send"]
    XCTAssertTrue(button.waitForExistence(timeout: 60), "no document")
    button.tap()
    button.tap()
    let heard = app.webViews.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'heard'"))
    let twice = expectation(
      for: NSPredicate(format: "label == 'heard 2'"), evaluatedWith: heard.firstMatch)
    _ = XCTWaiter().wait(for: [twice], timeout: 10)
    // Another event has this time to arrive.
    sleep(1)
    XCTAssertEqual(heard.firstMatch.label, "heard 2")
  }
}
