import XCTest

final class Observe: XCTestCase {
  func testRequests() {
    continueAfterFailure = false
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    func find(_ id: String) -> XCUIElement { app.descendants(matching: .any)[id].firstMatch }
    let state = app.staticTexts["note-state"]
    // The content of a sheet can have the frame of a page. The sheet itself hangs below the top of
    // the window and reaches its bottom edge; a page's views fill the window or its safe area.
    func showsSheet() -> Bool {
      guard let window = try? app.windows.firstMatch.snapshot() else { return false }
      func hangs(_ element: XCUIElementSnapshot) -> Bool {
        element.frame.minY > 0 && element.frame.maxY == window.frame.maxY
          || element.children.contains(where: hangs)
      }
      return hangs(window)
    }
    func expect(_ text: String, sheet: Bool, _ step: String) {
      let limit = Date().addingTimeInterval(8)
      var seen = ("", false)
      repeat {
        RunLoop.current.run(until: Date().addingTimeInterval(0.1))
        seen = (state.exists ? state.label : "", showsSheet())
      } while seen != (text, sheet) && Date() < limit
      XCTAssertEqual(seen.0, text, step)
      XCTAssertEqual(seen.1, sheet, "\(step): in a sheet")
    }
    func expectHome(_ step: String) {
      XCTAssertTrue(find("open").wait(for: \.isHittable, toEqual: true, timeout: 8), step)
      XCTAssertFalse(state.exists, step)
    }
    expectHome("home")
    find("open").tap()
    expect("Note false 0", sheet: false, "a pushed page")
    find("change").tap()
    expect("Note true 0", sheet: true, "the page became a sheet")
    find("tap").tap()
    expect("Note true 1", sheet: true, "the sheet takes a press")
    find("change").tap()
    expect("Note false 1", sheet: false, "the sheet became a page")
    find("tap").tap()
    expect("Note false 2", sheet: false, "the page takes a press")
    find("change").tap()
    expect("Note true 2", sheet: true, "a sheet again")
    // A drag at the top closes a sheet, and the route goes back with it.
    let grip = find("note").coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.02))
    grip.press(forDuration: 0.05, thenDragTo: grip.withOffset(CGVector(dx: 0, dy: 600)))
    expectHome("the sheet was dragged away")
    find("open").tap()
    expect("Note true 2", sheet: true, "a visit that opens as a sheet")
    find("change").tap()
    expect("Note false 2", sheet: false, "that sheet became a page")
    find("close").tap()
    expectHome("the page closed")
  }
}
