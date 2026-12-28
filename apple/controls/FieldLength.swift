import UIKit

// UIKit's Undo steps name the ranges UIKit itself inserted. Shortening such a text afterwards
// leaves a step that reaches past its end, and Undo then ends the app. So the limit acts first:
// here on a key or a replacement, in `FieldPaste.swift` on a paste, and in `limitMark` on a
// composition that is about to be committed.
private enum FieldEdit {
  // What UIKit may insert next, by its distance from both ends of the text, and the text before.
  case inserting(start: Int, tail: Int, before: String?)
  case correcting
  // The text that was left when a key did not fit.
  case refused(String)
  // An Undo or Redo is running. It began with a text that fits.
  case restoring

  static let key = unsafeBitCast(FieldEdit.self, to: UnsafeRawPointer.self)
}

/// `maxlength` in UTF-16 code units. Only a plan that sets it has the member.
@MainActor func fieldLimit(_ row: ExactSceneFieldHints?) -> Int? {
  row.flatMap { $0.max_length_plus_one > 0 ? Int($0.max_length_plus_one) - 1 : nil }
}

extension SessionView {
  func lengthLimit(_ input: TextInputView) -> FieldLimit? {
    let row: ExactSceneFieldHints? = snapshot?.row(UInt32(clamping: input.tag), .fieldhints)
    guard let row, let units = fieldLimit(row) else { return nil }
    return FieldLimit(units: units, events: row.editor_events)
  }

  // With a proposal: whether UIKit may insert it. Without one: whether to report the change.
  func acceptFieldLength(_ input: TextInputView, _ proposal: (NSRange, String)?) -> Bool {
    let edit = objc_getAssociatedObject(input, FieldEdit.key) as? FieldEdit
    if case .correcting = edit { return proposal != nil }
    guard let limit = lengthLimit(input) else {
      if edit != nil { forgetFieldLength(input) }
      return true
    }
    let whole = input.textInputText
    let length = whole.utf16.count
    let restores = restoresText(input)
    if let (range, text) = proposal {
      let room = limit.units - length + range.length
      if restores {
        if length <= limit.units { remember(input, .restoring) }
        return true
      }
      // UIKit can end a composition in an editor of its own without a report.
      let backspace = text.isEmpty && range.length > 0 && input.selectedTextRange?.isEmpty == true
      if let corrected = settleFieldRange(input, range) {
        // The proposed deletion can fall entirely in the cut. Let UIKit find the character
        // before the corrected caret, including any combining marks.
        if backspace && corrected.length == 0 {
          input.selectedTextRange = input.textInputRange(corrected)
          input.deleteBackward()
          return false
        }
        let room = limit.units - input.textInputText.utf16.count + corrected.length
        let kept = limit.fitting(text, room)
        if !kept.isEmpty || corrected.length > 0, let target = input.textInputRange(corrected) {
          input.replace(target, withText: kept)
        }
        return false
      }
      if text.isEmpty || text.utf16.count <= room {
        if edit != nil { forgetFieldLength(input) }
        return true
      }
      var refused = false
      if case .refused(whole) = edit { refused = true }
      if text.utf16.count == 1, mayCompose(input, refused: refused) {
        remember(
          input,
          .inserting(start: range.location, tail: length - NSMaxRange(range), before: whole))
        return true
      }
      let kept = limit.fitting(text, room)
      if !kept.isEmpty || range.length > 0, let target = input.textInputRange(range) {
        forgetFieldLength(input)
        input.replace(target, withText: kept)
      }
      return false
    }
    if restores, let undo = input.undoManager {
      guard case .restoring = edit, length > limit.units else {
        forgetFieldLength(input)
        return true
      }
      // A key that was cut left two steps: the key and the cut. Take both together.
      let back = undo.isUndoing
      DispatchQueue.main.async { [weak self, weak input] in
        guard let self, let input, self.views[UInt32(clamping: input.tag)] === input,
          let limit = self.lengthLimit(input), input.textInputText.utf16.count > limit.units
        else { return }
        self.forgetFieldLength(input)
        if back ? undo.canUndo : undo.canRedo {
          back ? undo.undo() : undo.redo()
        } else {
          self.textInputDidEdit(input)
        }
      }
      return false
    }
    if let mark = input.markedTextRange {
      let start = input.offset(from: input.textInputStart, to: mark.start)
      let tail = input.offset(from: mark.end, to: input.endOfDocument)
      remember(input, .inserting(start: start, tail: tail, before: nil))
      return true
    }
    guard case .inserting(let start, let tail, let before) = edit else { return true }
    forgetFieldLength(input)
    guard start + tail <= length else { return true }
    let inserted = NSRange(location: start, length: length - tail - start)
    let kept = limit.fitting(
      (whole as NSString).substring(with: inserted), limit.units - start - tail)
    guard kept.utf16.count < inserted.length, let target = input.textInputRange(inserted) else {
      return true
    }
    // Replacing the whole insertion keeps UIKit's own Undo step inside the text.
    remember(input, .correcting)
    input.replace(target, withText: kept)
    let left = input.textInputText
    remember(input, .refused(left))
    return left != before
  }

  // Some keyboards build a character from several keys. The first key can start marked text, and
  // a later one can replace the character before it. Only the result shows whether that fits.
  // A Korean or Vietnamese keyboard does not see that its key was cut and would next replace the
  // character before it, so it gets one such key at a full field.
  private func mayCompose(_ input: TextInputView, refused: Bool) -> Bool {
    guard let mode = input.textInputMode?.primaryLanguage else { return !refused }
    let language = Locale.Language(identifier: mode)
    switch language.languageCode {
    case .chinese, .japanese: return true
    case .vietnamese: return !refused
    default: return !refused && language.script != .latin
    }
  }

  private func remember(_ input: TextInputView, _ edit: FieldEdit?) {
    objc_setAssociatedObject(input, FieldEdit.key, edit, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  // A silent commit can leave UIKit's next edit in the old coordinates. Collapse each
  // endpoint inside the cut to its start and shift the suffix back by the removed length.
  func settleFieldRange(_ input: TextInputView, _ range: NSRange) -> NSRange? {
    guard
      case .inserting(_, let tail, nil) = objc_getAssociatedObject(input, FieldEdit.key)
        as? FieldEdit,
      input.markedTextRange == nil
    else { return nil }
    let before = input.textInputText.utf16.count
    guard let limit = lengthLimit(input), before > limit.units else { return nil }
    settleFieldLength(input)
    let after = input.textInputText.utf16.count
    guard after < before else { return nil }
    func position(_ offset: Int) -> Int {
      let shifted = min(offset, max(after - tail, offset - (before - after)))
      return min(after, max(0, shifted))
    }
    return NSRange(position(range.location)..<position(NSMaxRange(range)))
  }

  // UIKit makes the editor of a header search and of a prompt, so `limitMark` does not reach
  // them. Return or the end of editing can come before UIKit reports their commit.
  func settleFieldLength(_ input: TextInputView) {
    guard case .inserting(_, _, nil) = objc_getAssociatedObject(input, FieldEdit.key) as? FieldEdit,
      input.markedTextRange == nil, let node = snapshot?.node(UInt32(clamping: input.tag))
    else { return }
    // The change event reads the field. An input handler needs the corrected text.
    if textInputIsChangeOnly(node.flags) {
      _ = acceptFieldLength(input, nil)
    } else {
      textInputDidEdit(input)
    }
  }

  // The limit does not apply to a value that the app assigns.
  func forgetFieldLength(_ input: TextInputView) { remember(input, nil) }
}

extension TextInputView {
  // Shorten a composition while it is still marked: UIKit then commits, and undoes, what fits.
  func limitMark(_ mark: (String, NSRange) -> Void) {
    guard let range = markedTextRange, let text = text(in: range),
      let limit = textInputHost?.lengthLimit(self)
    else { return }
    let kept = limit.fitting(text, limit.units - textInputText.utf16.count + text.utf16.count)
    guard kept.utf16.count < text.utf16.count else { return }
    mark(kept, NSRange(location: kept.utf16.count, length: 0))
  }
}
