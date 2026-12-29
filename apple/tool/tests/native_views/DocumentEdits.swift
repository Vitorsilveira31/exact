import CoreText
import Foundation

@main struct DocumentEdits {
  static func main() {
    let original = ReadingDocument(
      text: "🌱生の声を生かす",
      readings: [
        Reading(start: 2, end: 3, reading: "なま"),
        Reading(start: 6, end: 7, reading: "い"),
      ], revision: 0)
    precondition(original.isValid)
    let pair = Reading(start: 2, end: 4, reading: "なまの")
    let phrase = ReadingDocument(text: original.text, readings: [pair], revision: 1)
    for invalid in [
      [Reading(start: 1, end: 2, reading: "芽")],
      [Reading(start: 2, end: 2.5, reading: "なま")],
      [Reading(start: 2, end: 12, reading: "なま")],
      [pair, original.readings[0]], Array(original.readings.reversed()),
    ] {
      precondition(!ReadingDocument(text: original.text, readings: invalid, revision: 0).isValid)
    }
    func edit(_ doc: ReadingDocument, _ span: Range<Int>, _ replacement: String)
      -> ReadingDocument
    {
      let range = NSRange(span)
      let text = (doc.text as NSString).replacingCharacters(in: range, with: replacement)
      return doc.applying(range, text: text)
    }
    precondition(edit(phrase, 3..<3, "今").readings.isEmpty)
    precondition(edit(original, 3..<3, "\u{3099}").readings.count == 1)
    let inserted = edit(original, 2..<2, "今")
    let first = Reading(start: 3, end: 4, reading: "なま")
    let second = Reading(start: 7, end: 8, reading: "い")
    precondition(inserted.readings == [first, second])
    let storage = NSMutableAttributedString(string: inserted.text)
    let key = NSAttributedString.Key(kCTRubyAnnotationAttributeName as String)
    for (range, value, kept) in [(7..<8, "活", [first]), (3..<8, "生の声を活", [])] {
      let after = edit(inserted, range, value)
      precondition(range.lowerBound + value.utf16.count == 8)
      precondition(after.text == "🌱今生の声を活かす" && after.revision == 2)
      precondition(after.readings == kept)
      storage.mutableString.setString(inserted.text)
      inserted.annotate(storage)
      precondition(storage.attribute(key, at: 7, effectiveRange: nil) != nil)
      storage.replaceCharacters(in: NSRange(range), with: value)
      after.annotate(storage)
      precondition((storage.attribute(key, at: 3, effectiveRange: nil) == nil) == kept.isEmpty)
      precondition(storage.attribute(key, at: 7, effectiveRange: nil) == nil)
    }
    precondition(edit(inserted, 7..<8, "生").readings == [first])
    precondition(
      edit(inserted, 0..<3, "").readings == [
        Reading(start: 0, end: 1, reading: "なま"),
        Reading(start: 4, end: 5, reading: "い"),
      ])
  }
}
