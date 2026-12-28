import Foundation

/// The text of an editor and the selection in it before the next composition, in UTF-16 units.
struct ComposedDraft {
  var text = ""
  var selection = NSRange()

  /// The part of the text that a new composition replaces, where `head` and `tail` units of the
  /// text stand around the marked range. An app's write can leave another text here: then `nil`.
  func replaced(in shown: String, head: Int, tail: Int) -> String? {
    let (now, old) = (shown.utf16, text.utf16)
    let selected = old.dropFirst(head).dropLast(tail)
    if selection == NSRange(location: head, length: selected.count),
      old.count == head + selected.count + tail, old.starts(with: now.prefix(head)),
      old.suffix(tail).elementsEqual(now.suffix(tail))
    {
      return String(selected)
    }
    // An input method can also mark text that is already there.
    return now.elementsEqual(old) ? "" : nil
  }
}
