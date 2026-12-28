import XCTest

final class Observe: XCTestCase {
  func testPosition() {
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    let dot = app.descendants(matching: .any).matching(
      NSPredicate(format: "label ==[c] 'My location'")
    ).firstMatch
    XCTAssertTrue(dot.waitForExistence(timeout: 15))
    let start = dot.frame.midX
    func waitForX(_ expected: CGFloat) {
      let moved = NSPredicate { _, _ in abs(dot.frame.midX - expected) < 4 }
      expectation(for: moved, evaluatedWith: dot)
      waitForExpectations(timeout: 10)
    }
    app.buttons["Move east"].tap()
    waitForX(start + 512 * 4096 * 0.02 / 360)
    app.buttons["Recenter"].tap()
    waitForX(start)

    // The cone tints the map blue toward the heading.
    func blue(_ x: CGFloat, _ y: CGFloat) -> CGFloat {
      let image = app.screenshot().image
      let at = CGPoint(x: dot.frame.midX + x, y: dot.frame.midY + y)
      let format = UIGraphicsImageRendererFormat()
      format.scale = 1
      format.preferredRange = .standard
      let mean = UIGraphicsImageRenderer(size: CGSize(width: 1, height: 1), format: format).image {
        $0.cgContext.interpolationQuality = .high
        $0.cgContext.scaleBy(x: 1 / 8, y: 1 / 8)
        image.draw(at: CGPoint(x: 4 - at.x, y: 4 - at.y))
      }
      var bytes = [UInt8](repeating: 0, count: 4)
      let context = CGContext(
        data: &bytes, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4,
        space: CGColorSpace(name: CGColorSpace.sRGB)!,
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
      context.draw(mean.cgImage!, in: CGRect(x: 0, y: 0, width: 1, height: 1))
      return CGFloat(bytes[2]) - CGFloat(bytes[0])
    }
    func waitForCone(
      _ message: String, _ ready: @escaping (_ east: CGFloat, _ north: CGFloat) -> Bool
    ) {
      let turned = NSPredicate { _, _ in ready(blue(24, 0), blue(0, -24)) }
      let wait = XCTNSPredicateExpectation(predicate: turned, object: nil)
      XCTAssertEqual(XCTWaiter().wait(for: [wait], timeout: 20), .completed, message)
    }
    waitForCone("the cone does not point east") { $0 > $1 + 20 }
    app.buttons["Face north"].tap()
    waitForCone("the cone does not point north") { $1 > $0 + 20 }

    // The circle beside the dot, away from the cone.
    func waitForCircle(_ message: String, _ ready: @escaping (CGFloat) -> Bool) {
      let tinted = NSPredicate { _, _ in ready(blue(0, 18)) }
      let wait = XCTNSPredicateExpectation(predicate: tinted, object: nil)
      XCTAssertEqual(XCTWaiter().wait(for: [wait], timeout: 20), .completed, message)
    }
    waitForCircle("the circle is not blue") { $0 > 10 }
    app.buttons["Red accent"].tap()
    waitForCircle("the circle keeps its color") { $0 < -10 }
  }
}
