import UIKit

@inline(__always) private func cancelPendingAutofocus<T>(_ host: T) {}

extension SessionView {
  @inline(__always) private func selectEditorText<T>(_ id: T) {}

  func takeFinalBlur(_ commands: inout ArraySlice<(UInt32, UInt32)>) -> UInt32? {
    guard commands.last?.0 == 3 else { return nil }
    return commands.removeLast().1
  }

  func applyEditorCommand(_ kind: UInt32, _ id: UInt32) {
    cancelPendingAutofocus(self)
    if kind == 2 {
      focusEditor(id)
    } else if kind == 60 {
      selectEditorText(id)
    } else if kind == 3, let window, window.isKeyWindow, !window.isHidden,
      let input = KeyboardHost.firstResponder(in: window),
      KeyboardHost.owns(input, in: self)
    {
      _ = input.endEditing(false)
    }
  }

  @discardableResult
  func focusEditor(_ id: UInt32) -> Bool {
    guard let snapshot, !snapshot.fieldInert(id),
      let field = views[id] as? any TextInputView, field.textInputHost === self,
      field.textInputIsEnabled
    else { return false }
    return takeFocus(id, field)
  }
}
