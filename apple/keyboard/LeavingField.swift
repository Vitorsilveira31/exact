import UIKit

/// The focused field of a node that has left the scene.
@MainActor final class LeavingField {
  let editor: any TextInputView
  var views: [UIView] = []
  let sequence: UInt64

  init(_ editor: any TextInputView, sequence: UInt64) {
    self.editor = editor
    self.sequence = sequence
  }
}

/// An apply runs with animations off. A focused field that leaves the window there takes the
/// keyboard along in one frame, so it stays until the scene has settled. It has to keep its place:
/// UIKit ends the editing of a field that moves to another view.
@MainActor func holdLeavingField(
  _ host: SessionView, _ whole: Bool, _ replaced: [UInt32], _ removed: [UInt32]
) {
  // When the first field of a form leaves the window, UIKit offers to save what the secure fields
  // hold. A code is no password, so its field is emptied first.
  for case let field as UITextField in removed.map({ host.views[$0] })
  where field.isSecureTextEntry && ![.password, .newPassword].contains(field.textContentType) {
    field.text = ""
  }
  if whole { return host.endLeavingField() }
  let focused = { (id: UInt32) in host.views[id]?.isFirstResponder == true }
  guard let id = replaced.first(where: focused) ?? removed.first(where: focused),
    let editor = host.views[id] as? any TextInputView, editor.markedTextRange == nil,
    !nativeSearchField(editor)
  else { return }
  host.endLeavingField()
  host.leavingField = LeavingField(editor, sequence: host.publication.sequence)
}

@MainActor func keepsLeavingField(_ host: SessionView, _ view: UIView) -> Bool {
  guard let leaving = host.leavingField, leaving.editor.isDescendant(of: view) else { return false }
  // A replacement can already own this node when the old editor resigns.
  if view === leaving.editor {
    leaving.editor.clearWindowEditing()
    leaving.editor.textInputRetireDelegate()
    (view as? UITextField)?.removeTarget(host, action: nil, for: .allEvents)
  }
  // Zero alpha excludes touches. Disabling interaction makes UIKit resign immediately.
  view.alpha = 0
  view.accessibilityElementsHidden = true
  leaving.views.append(view)
  return true
}

/// The acknowledgement can take a new revision before this callback runs. Only the
/// revision that removed the field can wait for its successor to take focus.
@MainActor func settleLeavingField(_ host: SessionView, through sequence: UInt64, next: Bool) {
  guard let leaving = host.leavingField, sequence >= leaving.sequence else { return }
  if next, sequence == leaving.sequence, leaving.editor.isFirstResponder { return }
  host.endLeavingField()
}

extension SessionView {
  /// Whether nothing in the window has the focus, except a field that is about to leave it.
  func focusIsFree(in window: UIWindow) -> Bool {
    guard let focused = KeyboardHost.firstResponder(in: window) else { return true }
    guard let leaving = leavingField else { return false }
    return leaving.editor === focused && !leaving.views.isEmpty
  }
  /// The keyboard goes, and the page moves with it, unless another field has the focus by now.
  func endLeavingField() {
    guard let leaving = leavingField else { return }
    leavingField = nil
    if !leaving.views.isEmpty, leaving.editor.isFirstResponder {
      leaving.editor.resignFirstResponder()
    }
    for view in leaving.views { view.removeFromSuperview() }
  }
}
