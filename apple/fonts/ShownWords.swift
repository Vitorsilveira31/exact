import Foundation

/// The words for a pill: its Markdown source, its label or its name.
enum PillWords { case source, label, spoken }

/// Whether a text shows characters that are not its own: a pill, or a sign that holds room.
func hasStandIns(_ text: NSAttributedString, _ range: NSRange) -> Bool {
  if text.containsAttachments(in: range) { return true }
  var found = false
  text.enumerateAttribute(runRoomKey, in: range) { sign, _, stop in
    if sign != nil { (found, stop.pointee) = (true, true) }
  }
  return found
}

/// The text of a range as its app wrote it, with words in the place of each pill and without the
/// signs that hold room.
func atomSource(
  _ text: NSAttributedString, _ range: NSRange, _ words: PillWords = .source
) -> String {
  let result = NSMutableString(string: (text.string as NSString).substring(with: range))
  // Two equal pills side by side share one run of attributes, so each character is read alone.
  for at in (0..<range.length).reversed() {
    let attributes = text.attributes(at: range.location + at, effectiveRange: nil)
    let own = attributes[runRoomKey] == nil ? pillWords(attributes[.attachment], words) : ""
    if let own { result.replaceCharacters(in: NSRange(location: at, length: 1), with: own) }
  }
  return result as String
}

/// The range in the text that the app wrote.
func appRange(_ text: NSAttributedString, _ range: NSRange) -> NSRange {
  let before = atomSource(text, NSRange(location: 0, length: range.location), .label)
  return NSRange(
    location: before.utf16.count, length: atomSource(text, range, .label).utf16.count)
}

/// The selected text of a group, whose range is in its document. Each paragraph comes with its
/// place there.
func copiedText(
  _ text: String, _ range: NSRange, _ paragraphs: () -> [(NSAttributedString, Int)]
) -> String {
  let result = NSMutableString(string: text)
  for (text, start) in paragraphs().reversed() {
    let cut = NSIntersectionRange(range, NSRange(location: start, length: text.length))
    guard cut.length > 0 else { continue }
    let source = atomSource(text, NSRange(location: cut.location - start, length: cut.length))
    let place = NSRange(location: cut.location - range.location, length: cut.length)
    result.replaceCharacters(in: place, with: source)
  }
  return result as String
}

let runRoomKey = NSAttributedString.Key("ExactRunRoom")

// A text with inline atoms links the concrete overload.
@inline(__always) private func pillWords<T>(_: T, _: PillWords) -> String? { nil }
