import AppKit

// AppKit asks before each edit, a field for its shared editor and a text area itself. Text that
// does not fit is cut there, so that Undo removes what was inserted. Marked text stays whole
// until its input method commits it. The cut then falls into the Undo step of the commit.
@MainActor private enum MarkedEnds {
  static let key = unsafeBitCast(MarkedEnds.self, to: UnsafeRawPointer.self)
}

@MainActor private enum AppEdit {
  static let key = unsafeBitCast(AppEdit.self, to: UnsafeRawPointer.self)
}

extension NSTextView {
  fileprivate var takesAppEdit: Bool { objc_getAssociatedObject(self, AppEdit.key) != nil }
}

/// Inserts text of the app, which can pass the limit like a value that it assigns.
@MainActor func insertAppText(_ editor: NSTextView, _ text: String, _ range: NSRange) {
  objc_setAssociatedObject(editor, AppEdit.key, true, .OBJC_ASSOCIATION_RETAIN)
  defer { objc_setAssociatedObject(editor, AppEdit.key, nil, .OBJC_ASSOCIATION_RETAIN) }
  editor.insertText(text, replacementRange: range)
}

extension MacTextDraft {
  // The text before the marked text and the text after it, in UTF-16 code units.
  fileprivate var markedEnds: NSRange? {
    get { (objc_getAssociatedObject(self, MarkedEnds.key) as? NSValue)?.rangeValue }
    set {
      objc_setAssociatedObject(
        self, MarkedEnds.key, newValue.map(NSValue.init(range:)), .OBJC_ASSOCIATION_RETAIN)
    }
  }
}

@MainActor private func fieldLimit(_ draft: any MacTextDraft) -> FieldLimit? {
  let row: ExactSceneFieldHints? = draft.host?.snapshot?.row(draft.nodeId, .fieldhints)
  guard let row, row.max_length_plus_one > 0 else { return nil }
  return FieldLimit(units: Int(row.max_length_plus_one) - 1, events: row.editor_events)
}

/// The start of `text` that `maxlength` leaves room for where it replaces `range` of the source.
@MainActor func fittingText(
  _ draft: any MacTextDraft, _ text: String, _ source: String, _ range: NSRange
) -> String {
  guard let limit = fieldLimit(draft) else { return text }
  return limit.fitting(text, limit.units - source.utf16.count + range.length)
}

extension MacTextDraft {
  // Markdown shows an image as one character. The limit counts the source.
  fileprivate func source(_ editor: NSTextView, _ range: inout NSRange) -> String {
    (editor as? SceneTextAreaView)?.sourceForSelection(&range) ?? editor.string
  }

  /// Whether AppKit may make this edit. The part that fits enters in its place.
  func admitsEdit(_ range: NSRange, _ text: String, in editor: NSTextView) -> Bool {
    let length = editor.string.utf16.count
    if editor.hasMarkedText() {
      let marked = NSUnionRange(editor.markedRange(), range)
      markedEnds = NSRange(
        location: marked.location, length: max(0, length - NSMaxRange(marked)))
      return true
    }
    // The limit is not for text that the app writes. A blur can commit a composition during such
    // a write, and that text is cut afterwards.
    if writingValue { return true }
    markedEnds = nil
    if editor.takesAppEdit { return true }
    if let undo = editor.undoManager, undo.isUndoing || undo.isRedoing { return true }
    var place = range
    let kept = fittingText(self, text, source(editor, &place), place)
    if kept.utf16.count == text.utf16.count { return true }
    if !kept.isEmpty || range.length > 0 { editor.insertText(kept, replacementRange: range) }
    return false
  }

  /// Cuts text that an input method has just committed. Returns the part that stays.
  func cutCommittedText(in editor: NSTextView) -> String? {
    guard let ends = markedEnds, !editor.hasMarkedText() else { return nil }
    markedEnds = nil
    let length = editor.string.utf16.count
    let end = length - ends.length
    guard end > ends.location else { return nil }
    var place = NSRange(ends.location..<end)
    let text = (editor.string as NSString).substring(with: place)
    let kept = fittingText(self, text, source(editor, &place), place)
    guard kept.utf16.count < text.utf16.count else { return nil }
    let publishes = !writingValue
    writingValue = true
    editor.insertText(
      "", replacementRange: NSRange(ends.location + kept.utf16.count..<end))
    if publishes { writingValue = false }
    return kept
  }
}

@MainActor func cutCommittedLine<Field: MacSingleLine>(_ field: Field) {
  if let editor = field.activeEditor { _ = field.cutCommittedText(in: editor) }
}

/// Whether a whole edit fits. Half of a Markdown command's edit could leave half a marker.
@MainActor func fitsLength(
  _ area: SceneTextAreaView, _ text: NSAttributedString, _ range: NSRange
) -> Bool {
  var place = range
  let source = area.sourceForSelection(&place)
  guard let limit = fieldLimit(area) else { return true }
  return sourceUnits(text) <= limit.units - source.utf16.count + place.length
}

/// A text area does not ask its delegate for an edit that it makes by itself.
class MacLimitedArea: MacLimitedBase {
  override func shouldChangeText(
    inRanges ranges: [NSValue], replacementStrings strings: [String]?
  ) -> Bool {
    // An edit of several selected ranges asks for one range at a time.
    if ranges.count == 1, let text = strings?.first,
      !admitsEdit(ranges[0].rangeValue, text, in: self)
    {
      return false
    }
    return super.shouldChangeText(inRanges: ranges, replacementStrings: strings)
  }

  /// AppKit asks about a picture as one character, so its Markdown is measured before that.
  /// The text of an input method is cut after its commit.
  override func insertText(_ value: Any, replacementRange: NSRange) {
    var value = value
    if !writingValue, !takesAppEdit, !hasMarkedText() {
      var place = replacementRange.location == NSNotFound ? selectedRange() : replacementRange
      if let text = value as? NSAttributedString {
        if sourceUnits(text) > text.length, !fitsLength(self, text, place) { return }
      } else if let text = value as? String {
        let source = sourceForSelection(&place)
        let kept = fittingText(self, text, source, place)
        if kept.isEmpty, !text.isEmpty, place.length == 0 { return }
        value = kept
      }
    }
    super.insertText(value, replacementRange: replacementRange)
  }

  override func didChangeText() {
    guard let kept = cutCommittedText(in: self) else { return super.didChangeText() }
    let publishes = !writingValue
    writingValue = true
    super.didChangeText()
    if publishes {
      writingValue = false
      publishEdit("insertText", data: kept)
    }
  }
}
