import XCTest

final class UniformTests: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")

  /// The colour of the screen to the right of a label.
  func colour(beside label: String) throws -> String {
    let text = app.staticTexts[label]
    XCTAssertTrue(text.waitForExistence(timeout: 10), "\(label): \(app.debugDescription)")
    let screen = XCUIScreen.main.screenshot().image
    let image = try XCTUnwrap(screen.cgImage)
    let at = CGPoint(x: text.frame.maxX + 12, y: text.frame.midY)
    var pixel = [UInt8](repeating: 0, count: 4)
    let context = try XCTUnwrap(
      CGContext(
        data: &pixel, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4,
        space: XCTUnwrap(CGColorSpace(name: CGColorSpace.sRGB)),
        bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue))
    let size = CGSize(width: image.width, height: image.height)
    let from = CGPoint(x: -at.x * screen.scale, y: at.y * screen.scale - size.height)
    context.draw(image, in: CGRect(origin: from, size: size))
    return pixel[..<3].map { String(format: "%02x", $0) }.joined()
  }

  func expect(_ label: String, _ wanted: String, _ when: String) throws {
    // A picture of the screen can be a frame older than what the test did.
    var seen = ""
    for _ in 0..<20 {
      seen = try colour(beside: label)
      if seen == wanted { return }
      Thread.sleep(forTimeInterval: 0.1)
    }
    XCTFail("beside \(label) \(when) is \(seen), not \(wanted)")
  }

  func testDrawing() throws {
    app.launch()
    try expect("Red", "ff0000", "at first")
    try expect("Yellow", "ffff00", "over the list")
    try expect("Purple", "800080", "over the pages")
    let list = app.staticTexts["Red"]
    let from = list.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0)).withOffset(
      CGVector(dx: 60, dy: 110))
    let to = from.withOffset(CGVector(dx: 0, dy: -90))
    from.press(forDuration: 0.05, thenDragTo: to, withVelocity: .slow, thenHoldForDuration: 0.3)
    try expect("Green", "00ff00", "after a scroll")
    try expect("Yellow", "ffff00", "after a scroll")
    app.buttons["ask-button"].tap()
    try expect("Cyan", "00ffff", "in the dialog")
    app.buttons["done"].tap()
    XCTAssertTrue(app.buttons["open"].waitForExistence(timeout: 10))
    app.buttons["open"].tap()
    try expect("Grey", "808080", "on a pushed page")
    try expect("Purple", "800080", "over a pushed page")
    app.buttons["back"].tap()
    try expect("Green", "00ff00", "after going back")
    XCUIDevice.shared.press(.home)
    XCTAssertTrue(app.wait(for: .runningBackground, timeout: 10))
    // The memory is given back after a second.
    Thread.sleep(forTimeInterval: 2)
    app.activate()
    try expect("Green", "00ff00", "after the background")
    try expect("Purple", "800080", "after the background")
  }
}
