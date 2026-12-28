import XCTest

final class Observe: XCTestCase {
  /// The width UIKit gives the same button here, in the test's own process, and the height of its
  /// title with 7 points above and below. `sizeThatFits` can add more around Arabic lines.
  @MainActor private func natural(
    _ title: String, _ size: String, width: CGFloat = 4096, like id: String = "ltr"
  ) -> CGSize {
    var config: UIButton.Configuration
    switch id {
    case "prominent": config = .borderedProminent()
    case "symbol": config = .bordered()
    default: config = .plain()
    }
    if id == "padded" { config.contentInsets.leading = 40 }
    config.title = title
    // A font with a text style would hyphenate a word that is wider than the button.
    config.titleTextAttributesTransformer = .init {
      var out = $0
      out.uiKit.font = .systemFont(ofSize: id == "prominent" ? 15 : $0.uiKit.font!.pointSize)
      return out
    }
    let button = UIButton()
    button.traitOverrides.preferredContentSizeCategory = .init(
      rawValue: "UICTContentSizeCategory\(size)")
    button.updateTraitsIfNeeded()
    if id == "symbol" {
      config.image = UIImage(systemName: "checkmark")
      config.preferredSymbolConfigurationForImage = .init(
        font: .preferredFont(forTextStyle: .body, compatibleWith: button.traitCollection))
    }
    button.configuration = config
    button.updateConfiguration()
    let size = button.sizeThatFits(CGSize(width: width, height: 4096))
    button.bounds.size = CGSize(width: width == 4096 ? size.width : width, height: size.height)
    button.layoutIfNeeded()
    return CGSize(width: size.width, height: button.titleLabel!.bounds.height + 14)
  }

  @MainActor func testWrappedTitle() throws {
    let title = "Continue without an account"
    for size in ["L", "XXXL", "AccessibilityXL"] {
      let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
      app.launchArguments = [
        "-UIPreferredContentSizeCategoryName", "UICTContentSizeCategory\(size)",
      ]
      app.launch()
      defer { app.terminate() }
      XCTAssertTrue(app.buttons["ltr"].waitForExistence(timeout: 10), app.debugDescription)
      /// Whether the button has the height of the whole title that UIKit draws at its width.
      func holdsTitle(_ id: String) -> Bool {
        let button = app.buttons[id]
        let needed = natural(button.label, size, width: button.frame.width, like: id)
        print("WrappedTitle \(size) \(id) \(button.frame.size) \(needed)")
        return button.frame.height >= needed.height - 2.5
      }
      for (id, width) in [
        ("ltr", 160), ("rtl", 160), ("normal", 160), ("prominent", 160), ("symbol", 180),
      ] as [(String, CGFloat)] {
        let button = app.buttons[id]
        XCTAssertTrue(holdsTitle(id), "\(id) \(size) cuts its title")
        XCTAssertEqual(button.frame.width, width, accuracy: 0.34, "\(id) \(size)")
        let needed = natural(button.label, size, width: width, like: id)
        XCTAssertGreaterThan(needed.height, natural("Go on", size, like: id).height + 10)
        XCTAssertLessThan(button.frame.height, needed.height + 2.5, "\(id) \(size)")
      }
      let line = app.buttons["short"].frame.height
      XCTAssertEqual(line, natural("Go on", size).height, accuracy: 2.5)
      for id in ["nowrap", "clamp", "second"] {
        XCTAssertEqual(app.buttons[id].frame.height, line, accuracy: 0.34, "\(id) \(size)")
      }
      XCTAssertEqual(app.buttons["height"].frame.height, 34, accuracy: 0.34)
      XCTAssertFalse(holdsTitle("height"), "a title that is cut passes")
      // One line fits beside the 40 points of padding and UIKit's own distance on the other side.
      XCTAssertTrue(holdsTitle("padded"), "padded \(size) cuts its title")
      if size == "L" {
        XCTAssertEqual(app.buttons["padded"].frame.height, line, accuracy: 0.34)
        let wide = app.buttons["natural"].frame
        XCTAssertEqual(wide.height, line, accuracy: 0.34)
        XCTAssertGreaterThanOrEqual(wide.width, natural(title, size).width - 0.34)
      }
      let shot = XCTAttachment(screenshot: app.screenshot())
      shot.name = size
      shot.lifetime = .keepAlways
      add(shot)
      let first = app.buttons["ltr"]
      first.tap()
      XCTAssertTrue(first.wait(for: \.label, toEqual: "Go on", timeout: 5))
      XCTAssertEqual(first.frame.height, line, accuracy: 0.34, "\(size) kept the lines")
    }
  }
}
