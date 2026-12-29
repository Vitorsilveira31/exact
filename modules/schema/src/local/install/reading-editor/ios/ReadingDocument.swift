import CoreText
import Foundation

extension Reading {
  fileprivate func range(in text: String) -> NSRange? {
    guard let a = Int(exactly: start), let b = Int(exactly: end),
      a >= 0, a < b, b <= text.utf16.count, !reading.isEmpty
    else { return nil }
    guard String.Index(utf16Offset: a, in: text).samePosition(in: text) != nil,
      String.Index(utf16Offset: b, in: text).samePosition(in: text) != nil
    else { return nil }
    return NSRange(a..<b)
  }
}

extension ReadingDocument {
  var isValid: Bool {
    var end = 0.0
    for span in readings {
      guard span.start >= end, span.range(in: text) != nil else { return false }
      end = span.end
    }
    return revision >= 0 && revision.rounded() == revision && revision < 9_007_199_254_740_992
  }

  // The input method may replace a span with the same characters. Only the
  // original edit range tells us which occurrences lost their readings.
  func applying(_ range: NSRange, text result: String) -> ReadingDocument {
    let delta = Double(result.utf16.count - text.utf16.count)
    let kept = readings.compactMap { span -> Reading? in
      let moved: Reading
      if span.end <= Double(range.location) {
        moved = span
      } else if span.start >= Double(NSMaxRange(range)) {
        moved = Reading(start: span.start + delta, end: span.end + delta, reading: span.reading)
      } else {
        return nil
      }
      // An adjacent combining mark can make a former boundary part of a character.
      return moved.range(in: result) == nil ? nil : moved
    }
    return ReadingDocument(text: result, readings: kept, revision: revision + 1)
  }

  func annotate(_ storage: NSMutableAttributedString) {
    let key = NSAttributedString.Key(kCTRubyAnnotationAttributeName as String)
    storage.beginEditing()
    storage.removeAttribute(key, range: NSRange(location: 0, length: storage.length))
    for span in readings {
      let ruby = CTRubyAnnotationCreateWithAttributes(
        .auto, .auto, .before, span.reading as CFString, [:] as CFDictionary)
      storage.addAttribute(key, value: ruby, range: span.range(in: text)!)
    }
    storage.endEditing()
  }
}
