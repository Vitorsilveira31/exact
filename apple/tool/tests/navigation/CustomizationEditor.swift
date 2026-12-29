import XCTest

final class Observe: XCTestCase {
  @MainActor func testEdit() {
    let app = XCUIApplication(bundleIdentifier: "org.exact.customizable")
    func button(_ key: String) -> XCUIElement { app.buttons[key].firstMatch }
    app.launchArguments = ["editor", "v1"]
    app.launch()
    if !button("Done").exists { button("History").press(forDuration: 1.2) }
    XCTAssertFalse(button("Library").isEnabled)
    XCTAssertFalse(button("Stats").exists)
    if !button("Stats").exists {
      let target = button("History").coordinate(withNormalizedOffset: CGVector(dx: 0.09, dy: 0.5))
      app.cells["Stats"].firstMatch.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
        .press(forDuration: 0.6, thenDragTo: target, withVelocity: .slow, thenHoldForDuration: 0.7)
    }
    button("Done").tap()
    XCTAssertTrue(button("Stats").exists)
    guard button("Stats").exists else { return }
    XCTAssertLessThan(button("Stats").frame.minX, button("History").frame.minX)
    app.terminate()
    app.launchArguments = ["editor", "v2"]
    app.launch()
    XCTAssertTrue(button("Données").exists)
    if button("Données").exists {
      XCTAssertLessThan(button("Données").frame.minX, button("Historique").frame.minX)
      XCTAssertLessThan(button("Bibliothèque").frame.minX, button("Données").frame.minX)
    }
    button("Historique").press(forDuration: 1.2)
    button("Reset").tap()
    if app.alerts.firstMatch.exists { app.alerts.firstMatch.buttons["Reset"].tap() }
    if button("Done").exists { button("Done").tap() }
    XCTAssertFalse(button("Données").exists)
    XCTAssertLessThan(button("Bibliothèque").frame.minX, button("Nouveau").frame.minX)
    XCTAssertLessThan(button("Nouveau").frame.minX, button("Historique").frame.minX)
  }
}
