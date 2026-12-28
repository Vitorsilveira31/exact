import XCTest

/// The pixels of every paint in the accent, in the appearance that the simulator has.
final class Observe: XCTestCase {
  typealias Colour = (red: UInt8, green: UInt8, blue: UInt8)

  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
  private let dark = IS_DARK

  /// The share of an element's pixels in a colour.
  @MainActor private func share(_ name: String, _ colour: Colour) throws -> Double {
    let element = app.descendants(matching: .any)[name].firstMatch
    XCTAssertTrue(element.waitForExistence(timeout: 20), "no \(name)")
    let image = try XCTUnwrap(element.screenshot().image.cgImage)
    let (width, height) = (image.width, image.height)
    var bytes = [UInt8](repeating: 0, count: width * height * 4)
    let space = try XCTUnwrap(CGColorSpace(name: CGColorSpace.sRGB))
    let context = try XCTUnwrap(
      CGContext(
        data: &bytes, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
        space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
    context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
    let near = { (a: UInt8, b: UInt8) in abs(Int(a) - Int(b)) <= 4 }
    let hits = stride(from: 0, to: bytes.count, by: 4).count {
      near(bytes[$0], colour.red) && near(bytes[$0 + 1], colour.green)
        && near(bytes[$0 + 2], colour.blue)
    }
    return Double(hits) / Double(width * height)
  }

  @MainActor private func check(_ place: String, _ colour: Colour) throws {
    for paint in ["text", "run", "fill", "border", "symbol", "drawing"] {
      let name = "\(place) \(paint)"
      let found = try share(name, colour)
      XCTAssertGreaterThan(found, 0.1, "\(name) is not \(colour)")
    }
  }

  @MainActor func testAccent() throws {
    app.launch()
    let system: Colour = dark ? (0x00, 0x91, 0xff) : (0x00, 0x88, 0xff)
    let changed: Colour = dark ? (0x55, 0xdd, 0x88) : (0x11, 0x77, 0x33)
    for outer in [(0x88, 0x44, 0xcc), changed, system] {
      try check("Outside", system)
      try check("Outer", outer)
      try check("Nested", (0xcc, 0x44, 0x11))
      app.buttons["Recolour"].tap()
    }
  }
}
