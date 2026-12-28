import XCTest

final class Observe: XCTestCase {
  // The gray row holds a dot, 60 points from its padding, and a black box beside it.
  func testChildPress() throws {
    let app = XCUIApplication(bundleIdentifier: "child-press")
    app.launch()
    defer { app.terminate() }
    let (row, other) = (app.buttons["size-1"], app.buttons["size-10"])
    XCTAssertTrue(row.waitForExistence(timeout: 10))
    let gray = 238.0
    try see(row, gray, 0, "before the press")
    let picked = app.staticTexts["picked"]

    let finger = row.coordinate(withNormalizedOffset: .zero)
      .withOffset(CGVector(dx: 40, dy: 40))
    // The finger rests on the dot, and leaves the row for the space below both.
    var held: XCUIScreenshot?
    var left: XCUIScreenshot?
    let taken = DispatchSemaphore(value: 0)
    DispatchQueue.global().asyncAfter(deadline: .now() + 2) {
      held = XCUIScreen.main.screenshot()
      Thread.sleep(forTimeInterval: 3.5)
      left = XCUIScreen.main.screenshot()
      taken.signal()
    }
    finger.press(
      forDuration: 4, thenDragTo: finger.withOffset(CGVector(dx: 0, dy: 400)),
      withVelocity: .fast, thenHoldForDuration: 4)
    XCTAssertEqual(taken.wait(timeout: .now() + 5), .success)
    let shown = try XCTUnwrap(held)
    let dot = try pixel(shown, row, 40)
    XCTAssertTrue(dot[0] > 240 && dot[1] < 60 && dot[2] < 60, "the held dot shows \(dot)")
    XCTAssertGreaterThan(try pixel(shown, row, 12)[0], 240, "the dot has not its full size")
    XCTAssertEqual(try Double(pixel(shown, row, 140)[0]), gray * 0.8, accuracy: 4)
    let beside = try pixel(shown, other, 40)
    XCTAssertTrue(beside[2] > 240 && beside[0] < 60, "the other row's dot shows \(beside)")
    let after = try XCTUnwrap(left)
    XCTAssertEqual(try Double(pixel(after, row, 40)[0]), gray, accuracy: 3, "slid off")
    XCTAssertEqual(try pixel(after, row, 140)[0], 0, accuracy: 3, "slid off")
    XCTAssertEqual(picked.label, "Picked 0")
    row.tap()
    XCTAssertTrue(picked.wait(for: \.label, toEqual: "Picked 1", timeout: 5))
    try see(row, gray, 0, "after a tap")
    print("ChildPress held \(dot), beside \(beside)")
  }

  private func see(_ row: XCUIElement, _ dot: Double, _ box: Double, _ when: String) throws {
    let picture = XCUIScreen.main.screenshot()
    XCTAssertEqual(try Double(pixel(picture, row, 40)[0]), dot, accuracy: 3, when)
    XCTAssertEqual(try Double(pixel(picture, row, 140)[0]), box, accuracy: 3, when)
  }

  /// The colour at `x` in the row, 40 points below its top.
  private func pixel(_ picture: XCUIScreenshot, _ row: XCUIElement, _ x: CGFloat) throws -> [UInt8]
  {
    let scale = picture.image.scale
    let point = CGPoint(x: (row.frame.minX + x) * scale, y: (row.frame.minY + 40) * scale)
    let place = CGRect(origin: point, size: CGSize(width: 1, height: 1))
    let dot = try XCTUnwrap(picture.image.cgImage?.cropping(to: place))
    var bytes = [UInt8](repeating: 0, count: 4)
    let context = try XCTUnwrap(
      CGContext(
        data: &bytes, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4,
        space: CGColorSpaceCreateDeviceRGB(),
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
    context.draw(dot, in: CGRect(x: 0, y: 0, width: 1, height: 1))
    return bytes
  }
}
