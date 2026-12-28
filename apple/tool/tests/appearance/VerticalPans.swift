import XCTest

final class Observe: XCTestCase {
  @MainActor func testVerticalPans() throws {
    let app = XCUIApplication(bundleIdentifier: "org.exact.scene-content-hit-probe")
    app.launchArguments = ["--vertical-pans"]
    app.launch()
    defer { app.terminate() }
    func drag(_ name: String, down: Bool, x: CGFloat = 0.125, flick: Bool = false) throws -> [Int] {
      let row = app.staticTexts[name]
      let start = row.coordinate(withNormalizedOffset: CGVector(dx: x, dy: down ? 0.25 : 0.75))
      let end = row.coordinate(withNormalizedOffset: CGVector(dx: x, dy: down ? 0.75 : 0.25))
      start.press(
        forDuration: 0.05, thenDragTo: end, withVelocity: flick ? .fast : .slow,
        thenHoldForDuration: flick ? 0 : 0.1)
      let value = try XCTUnwrap(row.value as? String)
      print("Vertical pan \(name) down=\(down) offsets \(value)")
      let offsets = value.split(separator: ",").compactMap { Int($0) }
      return try XCTUnwrap(offsets.count == 4 ? offsets : nil)
    }
    let nested = try drag("Nested", down: true)
    XCTAssertLessThan(nested[0], 80)
    XCTAssertEqual(nested[1], -12)
    let pinned = try drag("Pinned", down: false)
    XCTAssertGreaterThan(pinned[0], 0)
    XCTAssertEqual(pinned[1], 212)
    XCTAssertEqual(pinned[2], 1)
    let inward = try drag("Pinned", down: true)
    XCTAssertEqual(inward[0], pinned[0])
    XCTAssertLessThan(inward[1], 212)
    app.staticTexts["Short"].coordinate(withNormalizedOffset: CGVector(dx: 0.125, dy: 0.5)).tap()
    XCTAssertTrue(app.buttons["Chosen"].exists)
    let short = try drag("Short", down: false)
    XCTAssertGreaterThan(short[0], 0)
    XCTAssertEqual(short[1], 0)
    XCTAssertEqual(short[2], 1)
    let direct = try drag("Short", down: true, x: 0.75)
    XCTAssertLessThan(direct[0], short[0])
    XCTAssertEqual(direct[1], 0)
    XCTAssertEqual(direct[2], 2)
    let flick = try drag("Short", down: false, flick: true)
    XCTAssertEqual(flick, [200, 0, 3, direct[3] + 1])
    let refresh = try drag("Refresh", down: true)
    XCTAssertEqual(refresh[0], 80)
    XCTAssertEqual(refresh[2], 0)
    let right = try drag("Right", down: true, x: 0.875)
    XCTAssertLessThan(right[0], 120)
    XCTAssertEqual(right[1], -12)
    XCTAssertEqual(right[2], 1)
    XCTAssertEqual(try drag("Compact", down: false), [0, 200, 0, 0])
    XCTAssertEqual(try drag("Guarded", down: false), [0, 200, 0, 0])
    XCTAssertEqual(try drag("Independent", down: false), [0, 200, 0, 0])
  }
}
