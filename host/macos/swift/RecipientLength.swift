import AppKit

extension SceneRecipientField {
  @objc(textView:shouldChangeTextInRange:replacementString:)
  func textView(
    _ view: NSTextView, shouldChangeTextIn range: NSRange, replacementString text: String?
  ) -> Bool {
    guard let text, !text.isEmpty, !text.contains("\u{fffc}"), !view.hasMarkedText(),
      view.undoManager?.isUndoing != true, view.undoManager?.isRedoing != true,
      let row: ExactSceneFieldHints = host?.snapshot?.row(nodeId, .fieldhints),
      row.max_length_plus_one > 0
    else { return true }

    // Each attachment occupies one editor position. Count its address and the separators
    // that commitDraft sends, including a new separator when typing next to a token.
    let source = view.attributedString()
    let proposed = source.string
    var tokens: [(NSRange, String)] = []
    source.enumerateAttribute(.attachment, in: NSRange(0..<source.length)) { token, span, _ in
      // objectValue includes unfinished text but omits whitespace-only runs.
      guard let cell = (token as? NSTextAttachment)?.attachmentCell as? NSCell,
        let address = cell.objectValue as? String
      else { return }
      tokens.append((span, address))
    }
    let limit = FieldLimit(units: Int(row.max_length_plus_one) - 1, events: row.editor_events)
    func fits(_ insertion: String) -> Bool {
      let value = NSMutableString(string: proposed)
      for (span, address) in tokens.reversed() where span.location >= NSMaxRange(range) {
        value.replaceCharacters(in: span, with: "," + address + ",")
      }
      value.replaceCharacters(in: range, with: insertion)
      for (span, address) in tokens.reversed() where span.location < range.location {
        value.replaceCharacters(in: span, with: "," + address + ",")
      }
      return split(value as String).joined(separator: ", ").utf16.count <= limit.units
    }
    if fits(text) { return true }
    var low = 0
    var high = text.utf16.count
    while high - low > 1 {
      let mid = low + (high - low) / 2
      if fits(limit.fitting(text, mid)) { low = mid } else { high = mid }
    }
    let kept = limit.fitting(text, low)
    if !kept.isEmpty || range.length > 0 { view.insertText(kept, replacementRange: range) }
    return false
  }
}
