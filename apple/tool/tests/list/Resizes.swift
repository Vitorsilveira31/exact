import XCTest

final class Observe: XCTestCase {
  @MainActor func testResizes() {
    continueAfterFailure = false
    XCUIDevice.shared.orientation = .portrait
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launchArguments = ["--url", "exact3:///"]
    app.launch()
    defer {
      app.terminate()
      XCUIDevice.shared.orientation = .portrait
    }
    func expect(_ label: String) {
      XCTAssertTrue(app.staticTexts[label].waitForExistence(timeout: 15), app.debugDescription)
    }
    // The page lies between the safe areas that a turned phone has at both sides.
    let page = app.staticTexts.matching(NSPredicate(format: "label BEGINSWITH 'Page '")).firstMatch
    func expectPage() {
      let fits = NSPredicate { _, _ in
        page.label == "Page \(Int(app.windows.firstMatch.frame.width - 2 * page.frame.minX))"
      }
      wait(for: [expectation(for: fits, evaluatedWith: nil)], timeout: 15)
    }
    expect("Pane 100x40 at 8, 1 reports")
    expect("Label measured")
    expect("Read more")
    expectPage()
    app.buttons["Touch"].tap()
    expect("Other 1")
    expect("Pane 100x40 at 8, 1 reports")
    expect("Folds none 0")
    app.buttons["Fold"].tap()
    expect("Folds none 0 70")
    app.buttons["Fold"].tap()
    expect("Folds none 0 70 0")
    app.buttons["Widen"].tap()
    expect("Pane 200x40 at 8, 2 reports")
    app.buttons["Rename"].tap()
    expect("Label grew")
    XCUIDevice.shared.orientation = .landscapeLeft
    let turned = NSPredicate { _, _ in
      let frame = app.windows.firstMatch.frame
      return frame.width > frame.height
    }
    let turn = expectation(for: turned, evaluatedWith: nil)
    wait(for: [turn], timeout: 15)
    expectPage()
    expect("Pane 200x40 at 8, 2 reports")
  }
}
