import UIKit

extension TextInputView {
  // The enclosing range of a split selection includes text the person did not select.
  fileprivate var scanRange: NSRange? {
    if #available(iOS 26.0, *), let area = self as? UITextView {
      let ranges = area.selectedRanges
      return ranges.count == 1 ? ranges.first : nil
    }
    return textInputSelection
  }
}

/// A UIKeyInput receives only accepted text. A UITextInput would receive marked previews.
private final class ScanText: UIView, UIKeyInput {
  let id, generation: UInt32
  let source: String
  let range: NSRange

  init(_ editor: TextInputView, _ node: ExactSceneNode, _ selection: NSRange) {
    (id, generation) = (node.node, node.generation)
    (source, range) = (editor.textInputText, selection)
    super.init(frame: .zero)
    editor.addSubview(self)
    let end =
      editor is UITextField
      ? UITextField.textDidEndEditingNotification : UITextView.textDidEndEditingNotification
    NotificationCenter.default.addObserver(
      self, selector: #selector(end(_:)), name: end, object: editor)
  }

  required init?(coder: NSCoder) { nil }

  @objc private func end(_ note: Notification) { removeFromSuperview() }

  var hasText: Bool { false }
  func deleteBackward() {}

  func insertText(_ text: String) {
    guard let editor = superview as? TextInputView else { return }
    removeFromSuperview()
    guard !text.isEmpty, let host = editor.textInputHost,
      host.views[id] === editor, host.snapshot?.node(id)?.generation == generation,
      editor.isFirstResponder, editor.window != nil, editor.markedTextRange == nil,
      host.textInputPermitsEdit(editor), !editor.textInputIsSecure,
      editor.scanRange == range, source.utf8.elementsEqual(editor.textInputText.utf8)
    else { return }
    // Programmatic insertion skips the delegate. It may make a shorter replacement itself.
    if let area = editor as? UITextView {
      guard area.delegate?.textView?(area, shouldChangeTextIn: range, replacementText: text) == true
      else { return }
    } else if !host.textInputPermitsEdit(editor, replacing: (range, text)) {
      return
    }
    editor.insertText(text)
  }
}

@MainActor func scanDisabled(_ host: SessionView, _ id: UInt32, _ view: UIView) -> Bool {
  (view as? UIControl)?.isEnabled == false && host.snapshot?.editorAction(id) == .scan
}

extension SessionView {
  func includeScanButtons(_ gates: inout Set<UInt32>, _ scene: Snapshot) {
    for id in gates where views[id] is TextInputView {
      for (button, _) in scene.selectionActions(after: id, in: .scan) {
        gates.insert(button.node)
      }
    }
  }

  func cameraCommandAvailable(_ id: UInt32, _ sender: UIView) -> Bool {
    guard let scene = snapshot, scene.editorAction(id) == .scan else { return true }
    guard let target = scene.selectionEditor(before: id),
      let editor = views[target] as? TextInputView, textInputPermitsEdit(editor)
    else { return false }
    return editor.canPerformAction(
      #selector(UIResponder.captureTextFromCamera(_:)), withSender: sender)
  }

  func retireScan(_ editor: TextInputView) {
    editor.subviews.first { $0 is ScanText }?.removeFromSuperview()
  }

  func scanRecipient(_ id: UInt32) -> (UIResponder & UIKeyInput)? {
    guard let scene = snapshot, scene.editorAction(id) == .scan,
      let button = scene.node(id), scene.runs(button),
      let target = scene.selectionEditor(before: id), let node = scene.node(target),
      let editor = views[target] as? TextInputView,
      editor.window != nil, !editor.textInputIsSecure, textInputPermitsEdit(editor),
      editor.isFirstResponder || editor.becomeFirstResponder(), editor.markedTextRange == nil,
      let selection = editor.scanRange
    else { return nil }
    retireScan(editor)
    return ScanText(editor, node, selection)
  }

  func scanText(_ id: UInt32) -> Bool {
    guard snapshot?.editorAction(id) == .scan else { return false }
    if let button = views[id] as? UIControl, button.isEnabled,
      cameraCommandAvailable(id, button), let recipient = scanRecipient(id)
    {
      button.sendAction(UIAction.captureTextFromCamera(responder: recipient, identifier: nil))
    }
    return true
  }
}
