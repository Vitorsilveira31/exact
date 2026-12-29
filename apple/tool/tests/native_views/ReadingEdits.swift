import CoreText
import ExactAppModules
import LocalReadingEditor
import UIKit

@main struct ReadingEdits {
  struct Change: Decodable { let args: [ReadingDocument] }

  @MainActor static func main() throws {
    let window = UIWindow(frame: UIScreen.main.bounds)
    let root = UIViewController()
    window.rootViewController = root
    window.makeKeyAndVisible()
    var edits = [ReadingDocument]()
    let events = ExactNativeEvents(
      emit: { _, value in
        let change = try! JSONDecoder().decode(Change.self, from: Data(value.utf8))
        edits.append(change.args[0])
      }, onIntrinsicSize: { _ in })
    let initial = ReadingDocument(
      text: "🌱生の声を生かす",
      readings: [
        Reading(start: 2, end: 3, reading: "なま"),
        Reading(start: 6, end: 7, reading: "い"),
      ], revision: 0)
    func props(_ document: ReadingDocument) throws -> [String: String] {
      ["document": String(decoding: try JSONEncoder().encode(document), as: UTF8.self)]
    }
    let provider = LocalReadingEditorProvider()
    let widget = try provider.views["reading-editor"]!.create(
      module: provider.init(context: ExactModuleContext()), props: props(initial),
      events: events)
    let field = widget.view as! UITextView
    field.traitOverrides.preferredContentSizeCategory = .large
    field.frame = CGRect(x: 0, y: 100, width: 320, height: 180)
    root.view.addSubview(field)
    defer { widget.destroy() }
    precondition(field.becomeFirstResponder())
    field.selectedRange = NSRange(2..<2)
    field.insertText("今")
    let first = Reading(start: 3, end: 4, reading: "なま")
    let second = Reading(start: 7, end: 8, reading: "い")
    let inserted = ReadingDocument(text: "🌱今生の声を生かす", readings: [first, second], revision: 1)
    precondition(edits == [inserted])
    let key = NSAttributedString.Key(kCTRubyAnnotationAttributeName as String)
    func annotated(_ offset: Int) -> Bool {
      field.textStorage.attribute(key, at: offset, effectiveRange: nil) != nil
    }
    for (span, value, kept) in [(7..<8, "活", [first]), (3..<8, "生の声を活", [])] {
      let count = edits.count
      field.selectedRange = NSRange(span)
      if span.count == 1 {
        field.insertText(value)
      } else {
        field.setMarkedText("せい", selectedRange: NSRange(2..<2))
        try widget.setProps(props(inserted))
        precondition(field.markedTextRange != nil && edits.count == count)
        field.setMarkedText(value, selectedRange: NSRange(5..<5))
        precondition(edits.count == count)
        field.unmarkText()
      }
      precondition(field.selectedRange == NSRange(8..<8))
      precondition(edits.count == count + 1 && edits.last!.readings == kept)
      precondition(edits.last!.text == "🌱今生の声を活かす")
      precondition(!annotated(7) && annotated(3) == !kept.isEmpty)
      try widget.setProps(props(edits.last!))
      field.undoManager!.undo()
      precondition(field.text == inserted.text && annotated(3) && annotated(7))
      precondition(edits.count == count + 2 && edits.last!.readings == inserted.readings)
      precondition(edits.last!.revision == Double(edits.count))
    }
    field.undoManager!.redo()
    precondition(edits.count == 6 && edits.last!.readings.isEmpty)
    field.undoManager!.undo()
    field.selectedRange = NSRange(7..<8)
    field.setMarkedText("い", selectedRange: NSRange(1..<1))
    field.insertText("活")
    precondition(edits.count == 8 && edits.last!.readings == [first])
    field.undoManager!.undo()
    field.selectedRange = NSRange(7..<8)
    field.insertText("生")
    precondition(edits.count == 10 && edits.last!.readings == [first])
    field.undoManager!.undo()
    precondition(annotated(7))
    let reset = ReadingDocument(text: inserted.text, readings: [second], revision: 12)
    field.setMarkedText("なま", selectedRange: NSRange(2..<2))
    try widget.setProps(props(reset))
    precondition(field.markedTextRange != nil)
    field.unmarkText()
    precondition(edits.count == 11 && !field.undoManager!.canUndo)
    precondition(field.text == inserted.text && !annotated(3) && annotated(7))
    precondition(field.textStorage.attribute(.font, at: 3, effectiveRange: nil) != nil)

    // Replacing the document twice must leave the next edit reversible.
    try widget.setProps(props(ReadingDocument(text: "別", readings: [], revision: 13)))
    try widget.setProps(
      props(ReadingDocument(text: initial.text, readings: initial.readings, revision: 14)))
    let pending = ReadingDocument(text: "別", readings: [], revision: 20)
    func insertNow() {
      field.selectedRange = NSRange(2..<2)
      field.insertText("今")
      precondition(field.text == inserted.text && edits.last!.readings == inserted.readings)
      precondition(annotated(3) && annotated(7))
    }
    insertNow()
    let history = field.undoManager!
    history.undo()
    precondition(!history.canUndo && field.text == initial.text && annotated(2) && annotated(6))
    history.redo()
    precondition(!history.canRedo && field.text == inserted.text && annotated(3) && annotated(7))
    precondition(
      edits.suffix(3).map(\.readings) == [inserted.readings, initial.readings, inserted.readings])

    // Undo during conversion abandons its range and any queued app update.
    for update in [nil, pending] {
      field.selectedRange = NSRange(7..<8)
      field.setMarkedText("い", selectedRange: NSRange(1..<1))
      if let update { try widget.setProps(props(update)) }
      precondition(field.markedTextRange != nil)
      field.undoManager!.undo()
      precondition(field.markedTextRange == nil && field.text == initial.text)
      precondition(edits.last!.readings == initial.readings)
      if let update {
        precondition(edits.last!.revision > update.revision)
        try widget.setProps(props(update))
      }
      insertNow()
    }

    // Even if Undo restores the exact marked string, the mark must end.
    field.selectedRange = NSRange(7..<8)
    field.insertText("活")
    field.selectedRange = NSRange(7..<8)
    field.setMarkedText("生", selectedRange: NSRange(1..<1))
    precondition(field.markedTextRange != nil)
    field.undoManager!.undo()
    precondition(field.markedTextRange == nil && annotated(7))

    let count = edits.count
    field.selectedRange = NSRange(2..<2)
    field.setMarkedText("い", selectedRange: NSRange(1..<1))
    precondition(field.markedTextRange != nil)
    field.deleteBackward()
    precondition(field.markedTextRange == nil && field.text == inserted.text)
    precondition(edits.count == count)
    field.undoManager!.undo()
    precondition(field.text == initial.text && !field.undoManager!.canUndo)

    field.selectedRange = NSRange(6..<7)
    field.traitOverrides.preferredContentSizeCategory = .accessibilityExtraExtraExtraLarge
    field.updateTraitsIfNeeded()
    let font = field.textStorage.attribute(.font, at: 2, effectiveRange: nil) as! UIFont
    let style =
      field.textStorage.attribute(.paragraphStyle, at: 2, effectiveRange: nil) as! NSParagraphStyle
    let size = UIFont.preferredFont(forTextStyle: .body, compatibleWith: field.traitCollection)
      .pointSize
    precondition(font.pointSize == size && style.lineSpacing == ceil(size / 2))
    precondition(field.textContainerInset.top == 8 + style.lineSpacing)
    precondition(annotated(2) && annotated(6) && field.selectedRange == NSRange(6..<7))
    precondition(edits.count == count + 1)

    // Supply the attributed replacement a rich paste can deliver to text storage.
    let paste = NSAttributedString(
      string: "活",
      attributes: [.font: UIFont.systemFont(ofSize: 84), .foregroundColor: UIColor.red])
    field.textStorage.replaceCharacters(in: field.selectedRange, with: paste)
    field.delegate?.textViewDidChange?(field)
    let attributes = field.textStorage.attributes(at: 6, effectiveRange: nil)
    precondition(edits.last!.text == "🌱生の声を活かす" && edits.last!.readings == [initial.readings[0]])
    precondition(
      attributes[.font] as? UIFont == font && attributes[.foregroundColor] as? UIColor == .label)
    precondition(
      (attributes[.paragraphStyle] as? NSParagraphStyle)?.lineSpacing == style.lineSpacing)
    history.undo()

    // Simulate a conversion that expands in either direction after the mark grows by one.
    insertNow()
    for start in [3, 7] {
      let prior = edits.count
      field.selectedRange = NSRange(location: start, length: 1)
      field.setMarkedText("せい", selectedRange: NSRange(2..<2))
      precondition(field.markedTextRange != nil && edits.count == prior)
      field.textStorage.replaceCharacters(in: NSRange(3..<9), with: "生の声を活")
      field.unmarkText()
      precondition(edits.count == prior + 1 && edits.last!.text == "🌱今生の声を活かす")
      precondition(edits.last!.readings.isEmpty && !annotated(3) && !annotated(7))
      history.undo()
      precondition(field.text == inserted.text && annotated(3) && annotated(7))
    }
    print("passed")
  }
}
