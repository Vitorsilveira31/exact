import UIKit

// The longest start of `text` that fits in `room` UTF-16 units without splitting a character.
func fitting(_ text: String, _ room: Int) -> String {
  let units = text as NSString
  guard units.length > room else { return text }
  var end = max(0, room)
  if end > 0, (0xDC00...0xDFFF).contains(units.character(at: end)) { end -= 1 }
  return units.substring(to: end)
}

// UIKit adds an Undo step for a whole paste even when the field refuses it or shortens it. That
// step reaches past the end of the text, and Undo then ends the app. A field that can do either
// inserts the pasted text itself, so the step names what was inserted.
extension SessionView: UITextPasteDelegate {
  // UIKit ends the app when a field refuses an Undo or a Redo, even if the field has turned
  // read-only since the edit. The app's own text then comes back.
  func restoresText(_ input: TextInputView) -> Bool {
    input.undoManager.map { $0.isUndoing || $0.isRedoing } ?? false
  }

  func syncFieldPaste(_ input: TextInputView, _ flags: UInt32) {
    guard let field = input as? any UITextPasteConfigurationSupporting else { return }
    let own = !permitsEdit(flags) || lengthLimit(input) != nil
    if own != (field.pasteDelegate === self) { field.pasteDelegate = own ? self : nil }
  }

  func textPasteConfigurationSupporting(
    _ field: any UITextPasteConfigurationSupporting, performPasteOf text: NSAttributedString,
    to range: UITextRange
  ) -> UITextRange {
    guard let input = field as? TextInputView, textInputPermitsEdit(input) else { return range }
    // UIKit can end a composition in an editor of its own without a report. The cut moves the range.
    let whole = input.textInputText
    settleFieldLength(input)
    guard input.textInputText == whole else { return input.selectedTextRange ?? range }
    let start = input.offset(from: input.beginningOfDocument, to: range.start)
    let replaced = input.offset(from: range.start, to: range.end)
    let kept =
      lengthLimit(input).map {
        fitting(text.string, $0 - input.textInputText.utf16.count + replaced)
      } ?? text.string
    guard !kept.isEmpty || replaced > 0 else { return range }
    forgetFieldLength(input)
    input.replace(range, withText: kept)
    return input.textInputRange(NSRange(location: start, length: kept.utf16.count)) ?? range
  }
}
