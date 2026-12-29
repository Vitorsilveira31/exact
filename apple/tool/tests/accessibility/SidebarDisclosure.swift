import XCTest

final class Observe: XCTestCase {
  func testSidebar() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    let birds = app.descendants(matching: .any)["birds"]
    let trees = app.descendants(matching: .any)["trees"]
    let favorites = app.buttons["favorites"]
    let recent = app.buttons["recent"]
    let detail = app.staticTexts["detail"]
    guard birds.waitForExistence(timeout: 10) else { return XCTFail(app.debugDescription) }
    birds.tap()
    guard detail.waitForExistence(timeout: 5) else { return XCTFail(app.debugDescription) }
    XCTAssertEqual(app.buttons.matching(NSPredicate(format: "label == 'Favorites'")).count, 1)
    XCTAssertTrue(birds.isSelected)
    favorites.coordinate(withNormalizedOffset: CGVector(dx: 0.95, dy: 0.5)).tap()
    XCTAssertTrue(birds.waitForNonExistence(timeout: 5))
    XCTAssertTrue(trees.exists && detail.exists)
    recent.tap()
    XCTAssertTrue(trees.waitForNonExistence(timeout: 5))
    XCTAssertTrue(detail.exists)
    favorites.tap()
    XCTAssertTrue(birds.waitForExistence(timeout: 5))
    XCTAssertTrue(birds.isSelected && !trees.exists && detail.exists)
    recent.tap()
    XCTAssertTrue(trees.waitForExistence(timeout: 5))
    XCTAssertTrue(birds.isSelected && detail.exists)
  }
}
