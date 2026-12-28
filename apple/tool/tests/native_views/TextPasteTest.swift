import UIKit
import XCTest

@MainActor final class Observe: XCTestCase {
  private func drain() async {
    await withCheckedContinuation { done in DispatchQueue.main.async { done.resume() } }
  }

  func testPaste() async {
    continueAfterFailure = false
    let target = PasteTarget()
    var values = [String]()
    target.accept = { values.append($0) }
    let first = Delayed()
    let second = Delayed()
    let last = Delayed()
    target.paste(itemProviders: [first])
    target.paste(itemProviders: [second])
    XCTAssertTrue(first.progress.isCancelled)
    first.reply?("late" as NSString, nil)
    second.reply?("current" as NSString, nil)
    second.reply?("duplicate" as NSString, nil)
    await drain()
    target.paste(itemProviders: [last])
    target.cancel()
    XCTAssertTrue(last.progress.isCancelled)
    last.reply?("removed" as NSString, nil)
    await drain()
    XCTAssertEqual(values, ["current"])

    let board = UIPasteboard.general
    let url = "https://example.org/feed"
    board.string = " \(url) "
    let app = XCUIApplication(bundleIdentifier: "PRODUCT_IDENTIFIER")
    app.launch()
    defer {
      app.terminate()
      board.items = []
    }
    let paste = app.buttons["Paste"]
    XCTAssertTrue(paste.waitForExistence(timeout: 10), app.debugDescription)
    XCTAssertTrue(paste.isEnabled)
    let enabled = paste.screenshot().pngRepresentation
    paste.tap()
    XCTAssertTrue(app.staticTexts["1 \(url)"].waitForExistence(timeout: 10), app.debugDescription)
    XCTAssertFalse(app.keyboards.firstMatch.exists)
    XCUIDevice.shared.press(.home)
    board.image = UIGraphicsImageRenderer(size: CGSize(width: 2, height: 2)).image { _ in }
    app.activate()
    // UIKit dims the control even when the accessibility element stays enabled.
    XCTAssertNotEqual(paste.screenshot().pngRepresentation, enabled)
    if paste.isEnabled { paste.tap() }
    XCTAssertTrue(app.staticTexts["1 \(url)"].exists)
    XCTAssertEqual(app.textFields["Feed URL"].value as? String, url)
    checkAnswers(app)
  }

  private func checkAnswers(_ app: XCUIApplication) {
    let answer = app.textFields["Answer"]
    XCTAssertTrue(answer.waitForExistence(timeout: 5), app.debugDescription)
    let editor = app.textFields["Editor"]
    let standard = app.textFields["Default"]
    let fields = [answer, editor, standard]
    let original = fields.map { $0.frame }
    for frame in original { XCTAssertGreaterThan(frame.height, 0) }
    XCTAssertLessThanOrEqual(answer.frame.maxY, editor.frame.minY)
    XCTAssertLessThanOrEqual(editor.frame.maxY, standard.frame.minY)
    app.buttons["Check"].tap()
    XCTAssertTrue(app.staticTexts["Rounded"].waitForExistence(timeout: 5))
    for (field, before) in zip(fields, original) {
      XCTAssertEqual(field.frame.size, before.size)
    }
    app.terminate()
    app.launchArguments = [
      "-UIPreferredContentSizeCategoryName", "UICTContentSizeCategoryAccessibilityL",
    ]
    app.launch()
    XCTAssertTrue(answer.waitForExistence(timeout: 5))
    for (field, before) in zip(fields, original) {
      XCTAssertGreaterThan(field.frame.height, before.height)
      XCTAssertEqual(field.frame.width, before.width, accuracy: 1)
    }
    answer.tap()
    answer.typeText("7")
    XCTAssertTrue(app.staticTexts["Answer [7]"].waitForExistence(timeout: 5))
    XCTAssertTrue(app.keyboards.firstMatch.exists)
    XCTAssertTrue(app.staticTexts["Rounded"].exists)
    answer.typeText("8")
    XCTAssertTrue(app.staticTexts["Answer [78]"].waitForExistence(timeout: 5))
    for field in fields { XCTAssertEqual(field.value as? String, "78") }
    answer.typeText("9")
    XCTAssertTrue(app.staticTexts["Two characters only"].waitForExistence(timeout: 5))
    XCTAssertEqual(answer.value as? String, "78")
    XCTAssertTrue(app.keyboards.firstMatch.exists)
  }
}

private final class Delayed: NSItemProvider, @unchecked Sendable {
  let progress = Progress(totalUnitCount: 1)
  var reply: (@Sendable (NSItemProviderReading?, Error?) -> Void)?

  override func canLoadObject(ofClass aClass: NSItemProviderReading.Type) -> Bool { true }

  override func loadObject(
    ofClass aClass: NSItemProviderReading.Type,
    completionHandler: @escaping @Sendable (NSItemProviderReading?, Error?) -> Void
  ) -> Progress {
    reply = completionHandler
    return progress
  }
}
