import XCTest

final class Observe: XCTestCase {
  /// The boxes around the symbol and the title that a button draws, in points.
  @MainActor private func ink(_ button: XCUIElement) -> (symbol: CGRect, title: CGRect) {
    let image = button.screenshot().image.cgImage!
    let (wide, high) = (image.width, image.height)
    var pixels = [UInt8](repeating: 0, count: wide * high * 4)
    let context = CGContext(
      data: &pixels, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * 4,
      space: CGColorSpaceCreateDeviceRGB(),
      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    context.draw(image, in: CGRect(x: 0, y: 0, width: wide, height: high))
    let share = CGFloat(wide) / button.frame.width
    func colour(_ x: Int, _ y: Int) -> (red: Int, blue: Int) {
      let at = (y * wide + x) * 4
      return (Int(pixels[at]), Int(pixels[at + 2]))
    }
    // The title is black, the symbol is red, and the bezel and the page are light grey.
    let ground = colour(Int(8 * share), high / 2).red
    var (symbol, title) = (CGRect.null, CGRect.null)
    for y in Int(3 * share)..<Int(CGFloat(high) - 3 * share) {
      for x in 0..<wide {
        let (here, dot) = (colour(x, y), CGRect(x: x, y: y, width: 1, height: 1))
        if here.red - here.blue > 60 {
          symbol = symbol.union(dot)
        } else if ground - here.red > 90 {
          title = title.union(dot)
        }
      }
    }
    let points = CGAffineTransform(scaleX: 1 / share, y: 1 / share)
    return (symbol.applying(points), title.applying(points))
  }

  @MainActor func testTitleFit() throws {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    app.launch()
    defer { app.terminate() }
    XCTAssertTrue(app.buttons["title"].waitForExistence(timeout: 10), app.debugDescription)
    let names = ["title", "symbol"]
    let whole = names.map { ink(app.buttons[$0]) }
    let height = app.buttons["title"].frame.height
    for step in 0...4 {
      let room: CGFloat = step == 1 ? 150 : step == 2 ? 125 : step == 3 ? 90 : 240
      let button = app.buttons["title"]
      let narrowed = NSPredicate { _, _ in abs(button.frame.width - room) < 0.34 }
      wait(for: [expectation(for: narrowed, evaluatedWith: nil)], timeout: 5)
      let shot = XCTAttachment(screenshot: app.screenshot())
      shot.name = "step \(step)"
      shot.lifetime = .keepAlways
      add(shot)
      for (name, whole) in zip(names, whole) {
        let button = app.buttons[name]
        let shown = ink(button)
        let wide = shown.title.width / whole.title.width
        let high = shown.title.height / whole.title.height
        print("TitleFit \(step) \(name) \(button.frame) \(shown) \(wide) \(high)")
        XCTAssertEqual(button.frame.height, height, accuracy: 0.34, "\(step) \(name)")
        XCTAssertEqual(button.label, "Japanese dictionary")
        if step == 0 || step == 4 {
          XCTAssertEqual(wide, 1, accuracy: 0.01, "\(step) \(name) keeps a smaller size")
          XCTAssertEqual(high, 1, accuracy: 0.03, "\(step) \(name) keeps a smaller size")
        } else {
          XCTAssertEqual(high, step == 1 ? 0.8 : 0.75, accuracy: 0.06, "\(step) \(name)")
          if step == 1 {
            XCTAssertEqual(wide, high, accuracy: 0.05, "\(name) is cut before the limit")
          } else {
            XCTAssertLessThan(wide, 0.7, "\(step) \(name) does not end with an ellipsis")
          }
        }
        if name == "symbol" {
          XCTAssertEqual(shown.symbol.width, whole.symbol.width, accuracy: 0.34, "\(step)")
          XCTAssertEqual(shown.symbol.height, whole.symbol.height, accuracy: 0.34, "\(step)")
        }
      }
      let kept = ink(app.buttons["kept"]).title.height
      XCTAssertEqual(kept, whole[0].title.height, accuracy: 0.67, "\(step) without `text-fit`")
      if step == 2 {
        let choice = app.buttons["choice"]
        let child = app.buttons["child"]
        let childHeight = ink(child).title.height
        let small = ink(choice).title.height
        XCTAssertEqual(small, ink(button).title.height, accuracy: 0.34)
        app.buttons["keep"].tap()
        XCTAssertEqual(button.label, "Japanese dictionaries")
        XCTAssertEqual(
          ink(button).title.height, small, accuracy: 0.34, "a new title lost its floor")
        let restored = ink(child).title.height
        print("TitleFit child \(childHeight) restored \(restored)")
        XCTAssertGreaterThan(restored, childHeight + 1)
        XCTAssertEqual(ink(choice).title.height, kept, accuracy: 0.34, "`none` stays small")
        app.buttons["keep"].tap()
        XCTAssertEqual(ink(child).title.height, childHeight, accuracy: 0.34)
        XCTAssertEqual(ink(choice).title.height, small, accuracy: 0.34, "it stays whole")
      }
      // The button still takes a tap near its corner.
      button.coordinate(withNormalizedOffset: CGVector(dx: 0.9, dy: 0.9)).tap()
    }
  }
}
