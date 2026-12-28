import XCTest

final class Observe: XCTestCase {
  let app = XCUIApplication(bundleIdentifier: "org.exact.canvas-queries")

  /// The colour that fills the drawing at its right edge.
  @MainActor func painted() -> String {
    let image = app.images["Drawing"].screenshot().image
    var pixel = [UInt8](repeating: 0, count: 4)
    let context = CGContext(
      data: &pixel, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4,
      space: CGColorSpace(name: CGColorSpace.sRGB)!,
      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    UIGraphicsPushContext(context)
    context.translateBy(x: 0, y: 1)
    context.scaleBy(x: 1, y: -1)
    image.draw(at: CGPoint(x: 30 - image.size.width, y: -10))
    UIGraphicsPopContext()
    return "#" + pixel[..<3].map { String(format: "%02x", $0) }.joined()
  }

  @MainActor func shows(_ colour: String) -> Bool {
    app.staticTexts[colour].exists && painted() == colour
  }

  @MainActor func expect(_ what: String, line: UInt = #line, _ ready: () -> Bool) {
    let end = Date.now + 10
    while !ready() && Date.now < end { usleep(50_000) }
    XCTAssertTrue(ready(), "\(what): painted \(painted()). \(app.debugDescription)", line: line)
  }

  @MainActor func testDrawsWhatTheQueryAnswers() {
    continueAfterFailure = false
    app.launch()
    XCTAssertTrue(app.images["Drawing"].waitForExistence(timeout: 10), app.debugDescription)
    expect("the first answer") { shows("#d02020") }
    XCTAssertFalse(shows("#20b060"), "the check accepts an answer to the wrong page")
    app.buttons["Next"].tap()
    expect("the next answer") { shows("#20b060") }
    app.buttons["Substitute"].tap()
    expect("the substituted colour") { painted() == "#2050d0" }
    XCTAssertFalse(shows("#20b060"), "the check accepts a drawing without the answer")
  }
}
