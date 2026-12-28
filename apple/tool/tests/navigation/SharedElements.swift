import XCTest

/// Only the first photo is red. It grows from 100 points in the list to 300 on its page.
final class Observe: XCTestCase {
  @MainActor func testSharedElements() throws {
    checkFlights()
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer { app.terminate() }
    let (small, large) = (app.buttons["Photo 0"], app.buttons["Large"])
    XCTAssertTrue(small.waitForExistence(timeout: 10))
    let list = small.frame.insetBy(dx: 20, dy: 20)

    let opening = try record { small.tap() }
    XCTAssertTrue(app.staticTexts["Pressed 0"].waitForExistence(timeout: 10))
    let page = large.frame
    XCTAssertEqual(page.width, 300, accuracy: 1)
    let detail = try red()
    expectOne(detail, at: page, "on its page")
    XCTAssertGreaterThan(detail.shadow, 100)
    expectOne(opening, between: list, and: page, "while the page opens")

    let edge = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: 2, dy: 500))
    func swipe(_ distance: CGFloat, _ speed: XCUIGestureVelocity, hold: TimeInterval) {
      edge.press(
        forDuration: 0.05, thenDragTo: edge.withOffset(CGVector(dx: distance, dy: 0)),
        withVelocity: speed, thenHoldForDuration: hold)
    }
    let before = try XCTUnwrap(large.screenshot().image.pngData())
    let held = try record { swipe(150, .slow, hold: 2) }
    expectOne(held, between: list, and: page, "in a held swipe")
    let paused = held.filter { (210...250).contains($0.box.width) }
    XCTAssertGreaterThan(paused.count, 3, "the photo did not stay under the finger")
    XCTAssertTrue(paused.allSatisfy { $0.shadow == 0 }, "a shadow stayed on a sliding page")
    XCTAssertTrue(app.staticTexts["Pressed 0"].waitForExistence(timeout: 10))
    expectOne(try red(), at: page, "after cancelling the swipe")
    XCTAssertEqual(
      large.screenshot().image.pngData(), before, "the detail image changed after cancellation")
    large.tap()
    XCTAssertTrue(app.staticTexts["Pressed 1"].waitForExistence(timeout: 5))

    swipe(330, .fast, hold: 0)
    XCTAssertTrue(small.waitForExistence(timeout: 10))
    expectOne(try red(), at: list, "back in the list")
    small.tap()
    XCTAssertTrue(app.staticTexts["Pressed 1"].waitForExistence(timeout: 10))

    let closing = try record { app.buttons["Close"].tap() }
    expectOne(closing, between: list, and: page, "while the app closes the page")
    XCTAssertTrue(small.waitForExistence(timeout: 10))
    expectOne(try red(), at: list, "in the list again")

    small.tap()
    XCTAssertTrue(app.staticTexts["Pressed 1"].waitForExistence(timeout: 10))
    let back = try record { app.navigationBars.buttons.firstMatch.tap() }
    expectOne(back, between: list, and: page, "on a native Back tap")
    XCTAssertTrue(small.waitForExistence(timeout: 10))
    expectOne(try red(), at: list, "after tapping Back")

    // The photo has no place in the list to fly to.
    small.tap()
    XCTAssertTrue(app.staticTexts["Pressed 1"].waitForExistence(timeout: 10))
    app.buttons["Scroll away"].tap()
    let alone = try record { app.buttons["Close"].tap() }
    let leaving = alone.filter { $0.box.minX > page.minX + 10 && !$0.box.isNull }
    XCTAssertFalse(leaving.isEmpty, "missed the departing page")
    for frame in leaving {
      XCTAssertEqual(
        frame.box.height, detail.box.height, accuracy: 1, "a photo flew to a hidden row")
    }
  }

  private typealias Photo = (box: CGRect, share: CGFloat, shadow: Int)

  private func expectOne(
    _ frames: [Photo], between small: CGRect, and large: CGRect, _ when: String
  ) {
    XCTAssertTrue(
      frames.contains {
        $0.box.width > small.width + 10 && $0.box.width < large.width - 10
          && $0.box.height > small.height + 3 && $0.box.height < large.height - 3
      }, "no movement \(when): \(frames)")
    XCTAssertTrue(
      frames.allSatisfy {
        $0.share > 0.9 && $0.box.width >= small.width - 2 && $0.box.width <= large.width + 2
          && $0.box.minX >= small.minX - 2 && $0.box.minX <= large.minX + 2
      }, "missing, displaced or multiple photos \(when): \(frames)")
  }

  private func expectOne(_ red: Photo, at frame: CGRect, _ when: String) {
    XCTAssertGreaterThan(red.share, 0.9, "one photo \(when): \(red)")
    for (seen, right) in [
      (red.box.minX, frame.minX), (red.box.minY, frame.minY), (red.box.width, frame.width),
      (red.box.height, frame.height),
    ] {
      XCTAssertEqual(seen, right, accuracy: 1.5, "\(when): \(red), not \(frame)")
    }
  }

  /// XCUITest waits for the event to finish. Sample the screen while it runs.
  private final class Capture {
    var shots: [XCUIScreenshot] = []
  }

  private func record(_ event: () -> Void) throws -> [Photo] {
    let capture = Capture()
    let done = DispatchSemaphore(value: 0)
    let stopped = DispatchSemaphore(value: 0)
    DispatchQueue.global().async {
      repeat {
        capture.shots.append(XCUIScreen.main.screenshot())
      } while done.wait(timeout: .now()) == .timedOut && capture.shots.count < 80
      stopped.signal()
    }
    event()
    done.signal()
    guard stopped.wait(timeout: .now() + 20) == .success else {
      XCTFail("screen recorder did not stop")
      return []
    }
    let frames = try capture.shots.map(red)
    print("UIKIT FIELD frames \(frames)")
    return frames
  }

  private func red(_ shot: XCUIScreenshot = XCUIScreen.main.screenshot()) throws -> Photo {
    let (width, height) = (Int(shot.image.size.width), Int(shot.image.size.height))
    let context = try XCTUnwrap(
      CGContext(
        data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
        space: XCTUnwrap(CGColorSpace(name: CGColorSpace.sRGB)),
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
    context.translateBy(x: 0, y: CGFloat(height))
    context.scaleBy(x: 1, y: -1)
    UIGraphicsPushContext(context)
    shot.image.draw(in: CGRect(x: 0, y: 0, width: width, height: height))
    UIGraphicsPopContext()
    defer { withExtendedLifetime(context) {} }
    let pixels = try XCTUnwrap(context.data).assumingMemoryBound(to: UInt8.self)
    var (box, count, shadow) = (CGRect.null, 0, 0)
    for y in 0..<height {
      for x in 0..<width {
        let i = (y * width + x) * 4
        if pixels[i] < 80 && pixels[i + 1] > 180 && pixels[i + 2] < 80 { shadow += 1 }
        guard pixels[i] > 180, pixels[i + 1] < 90, pixels[i + 2] < 90 else { continue }
        count += 1
        box = box.union(CGRect(x: x, y: y, width: 1, height: 1))
      }
    }
    return (box, box.isNull ? 0 : CGFloat(count) / (box.width * box.height), shadow)
  }
}
