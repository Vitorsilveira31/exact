import UIKit

extension EditorText {
  @objc fileprivate func edited(_ change: Notification) {
    if let input = change.object as? TextInputView { see(input.textInputText) }
  }
}

extension SessionView {
  // The parameters are concrete so that these overloads outrank the stubs of other files.
  func editorChanged(_ input: TextInputView) { EditorText.changed(input, input.textInputText) }

  /// The word that a selection event adds for a `TextRange`.
  func selectionName(_ input: TextInputView) -> String {
    editorName(input).map { " " + RangeCommit.word($0) } ?? ""
  }

  private func editorName(_ input: TextInputView) -> [UInt32]? {
    let id = UInt32(clamping: input.tag)
    guard views[id] === input, !input.textInputIsSecure,
      let generation = snapshot?.node(id)?.generation
    else { return nil }
    return EditorText.name(input, id, generation, input.textInputText) { text in
      // UIKit posts these for every edit and composition, but not for a write by the app.
      let edit =
        input is UITextField
        ? UITextField.textDidChangeNotification : UITextView.textDidChangeNotification
      NotificationCenter.default.addObserver(
        text, selector: #selector(EditorText.edited), name: edit, object: input)
    }
  }

  func commitRange(_ words: ArraySlice<(UInt32, UInt32)>) {
    var pending: RangeCommit?
    for (kind, argument) in words {
      _ = RangeCommit.consume(&pending, kind, argument) { answer($0.ticket, commit($0)) }
    }
  }

  /// UIKit replaces text and records the undo step without the focus, so the focus stays.
  private func commit(_ commit: RangeCommit) -> String {
    guard let input = views[commit.node] as? any TextInputView else { return "stale" }
    guard input.markedTextRange == nil else { return "composing" }
    let text = input.textInputText
    guard let name = editorName(input), name[...] == commit.name else { return "stale" }
    guard textInputPermitsEdit(input) else { return "readonly" }
    let selected = input.textInputSelection ?? NSRange()
    guard let edit = commit.edit(text, selected: selected, singleLine: input is UITextField),
      let at = edit.ranges(in: text, selected: selected),
      let target = input.textInputRange(at.target)
    else { return "invalid" }
    guard commit.replacement != nil else {
      return "current \(RangeCommit.words(commit.range, name))"
    }
    input.replace(target, withText: edit.text)
    let answer = commit.applied(edit, text, input.textInputText, editorName(input))
    if answer.hasPrefix("applied "), input.textInputSelection != at.selection {
      input.selectedTextRange = input.textInputRange(at.selection)
    }
    return answer
  }

  /// The edit's own input event is on its way already. Try again while the host cannot post.
  private func answer(_ ticket: UInt64, _ value: String) {
    guard session != nil else { return }
    if let scene = snapshot, let root = scene.order.first, let target = scene.nativeTarget(root),
      nativeInput(target, .rangecommit, request: ticket, value: value, reportError: false)
    {
      return
    }
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(16)) { [weak self] in
      self?.answer(ticket, value)
    }
  }
}
