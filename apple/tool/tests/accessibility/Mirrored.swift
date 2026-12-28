import XCTest

/// A slider, a progress bar, a switch, a select and a stepper begin at the side at which their
/// page's lines begin, also in a left-to-right part of a right-to-left page.
final class Observe: XCTestCase {
  func testMirrored() {
    let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
    for arabic in [false, true] {
      // The device's own language turns no control that has a direction.
      app.launchArguments =
        arabic ? ["-AppleTextDirection", "YES", "-NSForceRightToLeftWritingDirection", "YES"] : []
      app.launch()
      XCTAssertTrue(control(app, "ltr-slider").waitForExistence(timeout: 10), app.debugDescription)
      let names = [
        "slider", "progress", "switch", "select", "chevron", "button-chevron", "pill-chevron",
      ]
      for name in names {
        XCTAssertFalse(beginsAtRight(control(app, "ltr-\(name)")), "\(name) \(arabic)")
        XCTAssertTrue(beginsAtRight(control(app, "rtl-\(name)")), "right to left \(name) \(arabic)")
        XCTAssertFalse(beginsAtRight(control(app, "inner-\(name)")), "inner \(name) \(arabic)")
      }
      // The same controls turn while they are on screen.
      app.buttons["turn"].tap()
      let turned = XCTNSPredicateExpectation(
        predicate: NSPredicate { _, _ in
          names.allSatisfy { self.beginsAtRight(self.control(app, "ltr-\($0)")) }
        }, object: nil)
      XCTAssertEqual(XCTWaiter.wait(for: [turned], timeout: 10), .completed, "\(arabic)")
      // A drag to the left leads to the end of a right-to-left track.
      for (side, thumb, raises) in [("inner", 0.33, false), ("rtl", 0.67, true)] {
        let slider = control(app, "\(side)-slider")
        slider.coordinate(withNormalizedOffset: CGVector(dx: thumb, dy: 0.5)).press(
          forDuration: 0.1,
          thenDragTo: slider.coordinate(withNormalizedOffset: CGVector(dx: thumb - 0.2, dy: 0.5)))
        let level = Double(app.staticTexts["\(side)-level"].label) ?? 3
        XCTAssertEqual(level > 3, raises, "\(side): a drag to the left led to \(level)")
        XCTAssertNotEqual(level, 3, "\(side): the thumb did not move")
        // The first button of a stepper lowers the value.
        control(app, "\(side)-stepper").coordinate(
          withNormalizedOffset: CGVector(dx: 0.25, dy: 0.5)
        ).tap()
        let count = app.staticTexts["\(side)-count"]
        let counted = XCTNSPredicateExpectation(
          predicate: NSPredicate(format: "label == %@", raises ? "6" : "4"), object: count)
        XCTAssertEqual(
          XCTWaiter.wait(for: [counted], timeout: 10), .completed, "\(side): \(count.label)")
      }
      app.terminate()
    }
  }

  private func control(_ app: XCUIApplication, _ name: String) -> XCUIElement {
    app.descendants(matching: .any)[name].firstMatch
  }

  /// Whether the ink of a control lies to the right of its middle: the filled part of a track,
  /// or the title of a select. The tip of a chevron lies at the other side.
  private func beginsAtRight(_ element: XCUIElement) -> Bool {
    let image = element.screenshot().image.cgImage!
    let (wide, high) = (image.width, image.height)
    var bytes = [UInt8](repeating: 0, count: wide * high * 4)
    let context = CGContext(
      data: &bytes, width: wide, height: high, bitsPerComponent: 8, bytesPerRow: wide * 4,
      space: CGColorSpace(name: CGColorSpace.sRGB)!,
      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    context.draw(image, in: CGRect(x: 0, y: 0, width: wide, height: high))
    var rows = [(ink: Double, moment: Double)](repeating: (0, 0), count: high)
    for y in 0..<high {
      for x in 0..<wide {
        // The fills are blue and green, and the empty track and the thumb are grey and white.
        let red = bytes[(y * wide + x) * 4]
        guard red < 128 else { continue }
        rows[y].ink += 1
        rows[y].moment += Double(x)
      }
    }
    // The tip of a chevron: its arms reach to the other side.
    let chevron = element.identifier.hasSuffix("chevron")
    let inked = rows.indices.filter { rows[$0].ink > 0 }
    let middle = chevron && !inked.isEmpty ? (inked.first! + inked.last!) / 2 : high / 2
    let reach = chevron ? 4 : max(high / 10, 1)
    let band = rows[max(0, middle - reach)..<min(high, middle + reach)]
    let (ink, moment) = band.reduce((0.0, 0.0)) { ($0.0 + $1.ink, $0.1 + $1.moment) }
    let lean = moment / ink / Double(wide) - 0.5
    XCTAssertGreaterThan(abs(lean), 0.01, "\(element.identifier) has no side: \(ink) \(lean)")
    return (lean > 0) != chevron
  }
}
