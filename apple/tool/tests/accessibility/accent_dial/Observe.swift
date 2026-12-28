import XCTest

final class Observe: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")

  private func matches(_ frame: CGRect, _ rgb: Int) throws -> Int {
    let image = try XCTUnwrap(XCUIScreen.main.screenshot().image.cgImage)
    let scale = CGFloat(image.width) / app.frame.width
    let rect = frame.applying(CGAffineTransform(scaleX: scale, y: scale))
    let crop = try XCTUnwrap(image.cropping(to: rect))
    let (width, height) = (crop.width, crop.height)
    let space = try XCTUnwrap(CGColorSpace(name: CGColorSpace.sRGB))
    let context = try XCTUnwrap(
      CGContext(
        data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 4 * width,
        space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
    context.draw(crop, in: CGRect(x: 0, y: 0, width: width, height: height))
    defer { withExtendedLifetime(context) {} }
    let bytes = try XCTUnwrap(context.data).assumingMemoryBound(to: UInt8.self)
    return stride(from: 0, to: 4 * width * height, by: 4).reduce(0) { count, i in
      let close = (0..<3).allSatisfy {
        abs(Int(bytes[i + $0]) - ((rgb >> (16 - 8 * $0)) & 255)) <= 16
      }
      return close ? count + 1 : count
    }
  }

  private func element(_ label: String) -> XCUIElement {
    app.descendants(matching: .any)[label].firstMatch
  }

  /// Waits for more than 8 pixels of a colour in an element, or for none.
  private func wait(_ label: String, _ rgb: Int, shown: Bool = true, at frame: CGRect? = nil) {
    let frame = frame ?? element(label).frame
    let deadline = Date(timeIntervalSinceNow: 5)
    while ((try? matches(frame, rgb)) ?? 0 > 8) != shown {
      guard Date() < deadline else {
        return XCTFail("\(label) \(String(rgb, radix: 16)) \(shown)")
      }
      RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.1))
    }
  }

  private let controls = [
    "Hue", "Scheme", "Filled", "Link", "Switch", "Progress", "Auto", "Fill",
  ]

  private func check(_ chosen: String?, _ accent: Int, _ own: Int) {
    for label in controls + (chosen.map { [$0] } ?? []) { wait(label, accent) }
    wait("Own", own)
    wait("Own", accent, shown: false)
  }

  func testAccentDial() throws {
    let violet = (light: 0x7c47d9, dark: 0xc5a9ff)
    let lime = (light: 0x677823, dark: 0xb2cb52)
    let own = (light: 0xe0218a, dark: 0xff69b4)
    app.launch()
    XCTAssertTrue(app.sliders["Hue"].waitForExistence(timeout: 10), app.debugDescription)
    check("Violet", violet.light, own.light)

    app.sliders["Hue"].adjust(toNormalizedSliderPosition: 0.33)
    for label in controls { wait(label, violet.light, shown: false) }
    element("Lime").tap()
    check("Lime", lime.light, own.light)

    // The system dims the tint behind an alert, and restores the current one.
    let behind = ["Filled", "Fill"].map { ($0, element($0).frame) }
    app.buttons["Ask"].tap()
    let cancel = app.alerts.buttons["Cancel"]
    XCTAssertTrue(cancel.waitForExistence(timeout: 5), app.debugDescription)
    for (label, frame) in behind {
      wait(label, lime.light, shown: false, at: frame)
      wait(label, violet.light, shown: false, at: frame)
    }
    cancel.tap()
    check("Lime", lime.light, own.light)

    app.buttons["Scheme"].tap()
    check("Lime", lime.dark, own.dark)
    element("Violet").tap()
    check("Violet", violet.dark, own.dark)
    element("Lime").tap()
    app.textFields["Field"].tap()
    wait("Field", lime.dark)

    app.terminate()
    app.launch()
    XCTAssertTrue(app.sliders["Hue"].waitForExistence(timeout: 10), app.debugDescription)
    check("Lime", lime.light, own.light)
    app.terminate()
  }
}
