import UIKit

extension UITextField {
  func applyDecorations() {
    guard let host = textInputHost, let scene = host.snapshot, let id = UInt32(exactly: tag),
      host.views[id] === self, !isSecureTextEntry
    else { return }
    let wire = stringBytes {
      exact_snapshot_side_text(scene.raw, SceneTable.fielddecorations.rawValue, UInt64(id), $0)
    }
    guard !wire.isEmpty || attributedText?.containsFieldPaint == true else { return }
    if markedTextRange != nil {
      FieldPaintCompletion.watch(
        self, marked: { $0.markedTextRange != nil }, repaint: { $0.applyDecorations() })
      return
    }
    FieldPaintCompletion.cancel(self)
    guard let text, text.utf8.elementsEqual(scene.text(id).utf8) else { return }
    guard let spans = fieldSpans(wire) else {
      host.refuse("Invalid field decoration spans")
      return
    }
    let base = defaultTextAttributes
    let painted = NSMutableAttributedString(string: text, attributes: base)
    for span in spans where NSMaxRange(span.range) <= painted.length {
      span.paint(controlColour) { key, value in
        painted.addAttribute(key, value: value, range: span.range)
      }
    }
    if !spans.isEmpty {
      painted.addAttribute(
        .fieldPaint, value: true, range: NSRange(location: 0, length: painted.length))
    }
    guard attributedText != painted else { return }
    let selection = textInputSelection
    if isFirstResponder, let range = textRange(from: beginningOfDocument, to: endOfDocument) {
      // Assigning attributedText clears the undo history of an active field.
      let undo = undoManager
      undo?.disableUndoRegistration()
      let listens = delegate === host && host.listensToFieldEdits()
      if listens {
        removeTarget(host, action: #selector(SessionView.edit(_:)), for: .editingChanged)
      }
      replace(range, withAttributedText: painted)
      if listens { addTarget(host, action: #selector(SessionView.edit(_:)), for: .editingChanged) }
      undo?.enableUndoRegistration()
    } else {
      attributedText = painted
    }
    if let selection, selection != textInputSelection {
      selectedTextRange = textInputRange(selection)
    }
    if isFirstResponder { typingAttributes = base }
  }
}

extension NSAttributedString.Key {
  fileprivate static let fieldPaint = NSAttributedString.Key("ExactFieldPaint")
}

extension NSAttributedString {
  fileprivate var containsFieldPaint: Bool {
    var found = false
    enumerateAttribute(.fieldPaint, in: NSRange(location: 0, length: length)) { value, _, stop in
      if value != nil {
        found = true
        stop.pointee = true
      }
    }
    return found
  }
}

extension SessionView {
  func repaintLine(_ input: TextInputView) {
    (input as? UITextField)?.applyDecorations()
  }
}
