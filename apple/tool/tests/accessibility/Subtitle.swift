import XCTest

final class Observe: XCTestCase {
  /// The size UIKit gives the same button here, in the test's own process.
  @MainActor private func natural(_ id: String, _ next: String, _ size: String) -> CGSize {
    var config: UIButton.Configuration
    switch id {
    case "plain": config = .plain()
    case "prominent": config = .borderedProminent()
    default: config = .bordered()
    }
    if id == "large" { config.buttonSize = .large }
    if id == "small" || id == "bold" { config.buttonSize = .small }
    if id == "mini" { config.buttonSize = .mini }
    config.title = "Good"
    config.subtitle = next
    if id == "own" || id == "bold" {
      config.subtitleTextAttributesTransformer = .init {
        var out = $0
        let points = id == "own" ? 24 : $0.uiKit.font!.pointSize
        out.font = .systemFont(ofSize: points, weight: .bold)
        return out
      }
    }
    let button = UIButton(configuration: config)
    button.traitOverrides.preferredContentSizeCategory = .init(
      rawValue: "UICTContentSizeCategory\(size)")
    button.updateTraitsIfNeeded()
    button.updateConfiguration()
    return button.sizeThatFits(CGSize(width: 4096, height: 4096))
  }

  @MainActor func testSubtitle() throws {
    for size in ["L", "XXXL", "AccessibilityXL", "AccessibilityXXXL"] {
      let app = XCUIApplication(bundleIdentifier: "button-subtitle")
      app.launchArguments = [
        "-UIPreferredContentSizeCategoryName", "UICTContentSizeCategory\(size)",
      ]
      app.launch()
      defer { app.terminate() }
      let largest = size == "AccessibilityXXXL"
      let compact = ["small", "mini", "bold"]
      let faces = largest ? compact : compact + ["plain", "prominent", "large", "own"]
      for next in ["10 minutes", "2 days"] {
        for id in faces {
          let button = app.buttons[id]
          let label = "Good \(next)"
          XCTAssertTrue(
            button.label == label || button.wait(for: \.label, toEqual: label, timeout: 5),
            "\(id) \(size) is named \(button.label)")
          let (shown, needed) = (button.frame.size, natural(id, next, size))
          print("Subtitle \(size) \(id) \(next) \(shown) \(needed)")
          XCTAssertGreaterThanOrEqual(shown.width, needed.width - 0.34, "\(id) \(size)")
          XCTAssertGreaterThanOrEqual(shown.height, needed.height - 0.34, "\(id) \(size)")
          // Core gives a small or mini title the room of the button's text size.
          let spare: CGFloat = compact.contains(id) ? 8 : 2
          XCTAssertLessThan(shown.height, needed.height + spare, "\(id) \(size)")
        }
        if !largest {
          let symbol = app.buttons["symbol"].frame.height
          XCTAssertGreaterThan(symbol, natural("symbol", next, size).height + 10)
          let row = app.buttons["row"]
          XCTAssertEqual(row.label, "Good \(next)")
          XCTAssertLessThan(row.frame.height, app.buttons["prominent"].frame.height)
          XCTAssertGreaterThan(row.frame.width, app.buttons["prominent"].frame.width)
        }
        let shot = XCTAttachment(screenshot: app.screenshot())
        shot.name = "\(size) \(next)"
        shot.lifetime = .keepAlways
        add(shot)
        app.buttons["plain"].tap()
      }
    }
  }
}
