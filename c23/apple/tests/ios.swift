import XCTest

final class Observe: XCTestCase {
  @MainActor
  private func visibleFrame(_ app: XCUIApplication, matching label: NSPredicate) -> Data? {
    for window in app.windows.allElementsBoundByIndex {
      let bounds = window.frame.intersection(app.frame)
      guard !bounds.isEmpty else { continue }
      let matches = window.descendants(matching: .any).matching(label).allElementsBoundByIndex
      if matches.contains(where: { !bounds.intersection($0.frame).isEmpty }) {
        return app.screenshot().pngRepresentation
      }
    }
    return nil
  }

  @MainActor
  private func capture(_ version: String) throws {
    let env = ProcessInfo.processInfo.environment
    let app = XCUIApplication(bundleIdentifier: try XCTUnwrap(env[version]))
    // Launch from Home so the status bar cannot link back to a previous app.
    XCUIDevice.shared.press(.home)
    app.launch()
    defer { app.terminate() }
    if let press = env["EX_PRESS"] {
      let button = app.buttons[press]
      XCTAssertTrue(button.waitForExistence(timeout: 10), "Missing button \(press)")
      button.tap()
    }
    let label = try XCTUnwrap(env["EX_EXPECT"])
    let predicate = NSPredicate(format: "label == %@", label)
    let deadline = ProcessInfo.processInfo.systemUptime + 10
    var previous: Data?
    var seen = false
    // These static screens can finish laying out after the label appears.
    while ProcessInfo.processInfo.systemUptime < deadline {
      let current = autoreleasepool { visibleFrame(app, matching: predicate) }
      if let current, current == previous {
        let frame = XCTAttachment(data: current, uniformTypeIdentifier: "public.png")
        frame.name = version
        frame.lifetime = .keepAlways
        add(frame)
        return
      }
      if current != nil { seen = true }
      previous = current
      _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.075))
    }
    XCTFail(
      seen
        ? "\(version) did not stabilize with \(label)"
        : "\(version) never showed \(label) in a window")
  }

  @MainActor
  func testBothHosts() throws {
    continueAfterFailure = false
    try capture("EX_RUST")
    try capture("EX_C23")
  }
}
