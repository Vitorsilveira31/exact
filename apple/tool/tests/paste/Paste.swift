import UIKit
import XCTest

@MainActor final class PasteTests: XCTestCase {
  private let app = XCUIApplication(bundleIdentifier: "BUNDLE_ID")
  private let board = UIPasteboard.general
  private var log = ""

  private func text(_ id: String) -> String {
    let element = app.staticTexts[id]
    return element.exists ? element.label : ""
  }

  private func wait(_ what: String, _ ready: () -> Bool) {
    let deadline = Date().addingTimeInterval(20)
    while !ready() {
      guard Date() < deadline else {
        XCTFail("\(what), log \(text("log"))\n\(app.debugDescription)")
        return
      }
      RunLoop.current.run(until: Date().addingTimeInterval(0.1))
    }
  }

  private func menu(_ field: XCUIElement) -> XCUIElement {
    field.press(forDuration: 1)
    return app.menuItems["Paste"]
  }

  /// Pastes through the edit menu. The handler sees the value before the paste.
  private func paste(_ field: XCUIElement, _ carried: String, files: Int) {
    log += "[\(carried)|\(files)|\(text("noteState"))\(text("lineState"))]"
    let item = menu(field)
    guard item.waitForExistence(timeout: 10) else {
      return XCTFail("Paste is missing\n\(app.debugDescription)")
    }
    item.tap()
    // UIKit can drop a key while its menu closes.
    wait("the menu closes") { !item.exists }
    wait("expected \(log)") { text("log") == log }
    let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
    XCTAssertFalse(system.alerts.firstMatch.exists, "The system asked for permission")
  }

  private func paths() -> [String] {
    app.staticTexts.matching(NSPredicate(format: "identifier BEGINSWITH 'file '"))
      .allElementsBoundByIndex.map(\.label)
  }

  func testPaste() throws {
    let picture = UIGraphicsImageRenderer(size: CGSize(width: 7, height: 5)).image {
      UIColor.red.setFill()
      $0.fill(CGRect(x: 0, y: 0, width: 7, height: 5))
    }
    let png = try XCTUnwrap(picture.pngData())
    let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
    let report = folder.appendingPathComponent("été 50%.pdf")
    let page = CGRect(x: 0, y: 0, width: 70, height: 50)
    try UIGraphicsPDFRenderer(bounds: page).pdfData { $0.beginPage() }.write(to: report)
    let chart = folder.appendingPathComponent("chart.png")
    try png.write(to: chart)

    app.launch()
    let note = app.textViews["note"]
    let line = app.textFields["line"]
    XCTAssertTrue(note.waitForExistence(timeout: 20), app.debugDescription)

    // UIKit drops the first hardware key after a launch, in every field.
    note.tap()
    app.typeKey(.rightArrow, modifierFlags: [])

    for (name, field) in [("note", note), ("line", line)] {
      field.tap()

      board.setData(png, forPasteboardType: "public.png")
      paste(field, "", files: 1)
      XCTAssertEqual(paths().map { $0.components(separatedBy: "/").last }, ["image.png"])
      wait("the picture of \(name)") { app.images["Preview"].exists }

      board.itemProviders = try [report, chart].map {
        let item = try XCTUnwrap(NSItemProvider(contentsOf: $0))
        item.suggestedName = $0.lastPathComponent
        return item
      }
      paste(field, "", files: 2)
      XCTAssertEqual(
        paths().map { $0.components(separatedBy: "/").last }, ["été 50_.pdf", "chart.png"])
      let size = try XCTUnwrap(FileManager.default.attributesOfItem(atPath: report.path)[.size])
      if app.staticTexts["first"].exists {
        wait("a module reads the first file") { text("first") == "\(size) bytes" }
      }

      // A file manager adds the file's address and its name.
      let named = try XCTUnwrap(NSItemProvider(contentsOf: chart))
      named.registerObject("chart.png" as NSString, visibility: .all)
      named.suggestedName = "chart.png"
      board.itemProviders = [named]
      paste(field, "chart.png", files: 1)
      XCTAssertEqual(paths().map { $0.components(separatedBy: "/").last }, ["chart.png"])

      let address = "https://example.test/caf%C3%A9.png"
      board.setItems([["public.url": URL(string: address)!, "public.png": png]])
      paste(field, board.string ?? "", files: 1)
      XCTAssertEqual(text("\(name)State"), "", "A file changed the field")

      let link = #"<a href="https://example.org/tea">お茶</a>"#
      let page = Data([0xff, 0xfe]) + link.data(using: .utf16LittleEndian)!
      board.setItems([["public.utf8-plain-text": "お茶", "public.html": page]])
      paste(field, "お茶", files: 0)
      wait("the text of \(name)") { text("\(name)State") == "お茶" }
      XCTAssertEqual(text("html"), link)

      // A spreadsheet adds a picture of the cells it copied.
      board.setItems([
        [
          "public.utf8-plain-text": "cells", "public.png": png,
          "public.html": Data("<table></table>".utf8),
        ]
      ])
      let before = text("\(name)State")
      paste(field, "cells", files: 0)
      wait("the cells of \(name)") { text("\(name)State") != before }
      XCTAssertEqual(text("\(name)State").components(separatedBy: "cells").count, 2)
      XCTAssertEqual(text("html"), "<table></table>")

      app.typeKey("z", modifierFlags: .command)
      wait("undo in \(name)") { text("\(name)State") == before }

      log += "[cells|0|\(text("noteState"))\(text("lineState"))]"
      app.typeKey("v", modifierFlags: [.command, .option, .shift])
      wait("Paste and Match Style in \(name)") { text("log") == log }
      wait("its text in \(name)") { text("\(name)State") != before }
      XCTAssertEqual(text("\(name)State").components(separatedBy: "cells").count, 2)
      XCTAssertEqual(text("html"), "none")

      board.setData(png, forPasteboardType: "public.png")
      log += "[|1|\(text("noteState"))\(text("lineState"))]"
      app.typeKey("v", modifierFlags: .command)
      wait("the keyboard's paste into \(name)") { text("log") == log }
      log += "[|1|\(text("noteState"))\(text("lineState"))]"
      app.typeKey("v", modifierFlags: [.command, .option, .shift])
      wait("Paste and Match Style of a picture in \(name)") { text("log") == log }
    }

    let other = app.textFields["other"]
    other.tap()
    XCTAssertFalse(menu(other).waitForExistence(timeout: 3), "Paste offers a picture")
    XCTAssertEqual(text("log"), log)
  }
}
