import AppKit

@MainActor final class MacCompositionStart {
  private typealias Draft = (editor: ComposedDraft, value: String)
  private var draft: Draft = (ComposedDraft(), "")
  /// The text before the last change. AppKit can announce the text of a composition before its
  /// marked range, in one call.
  private var earlier: Draft?
  private var original = ""

  // A start handler can disable its field before the first input reaches the app.
  // Leave that draft for resumeDraft if the binding still holds the original.
  func interrupt(_ field: any MacTextDraft) {
    guard let scene = field.compositionOwner?.snapshot, let node = scene.node(field.nodeId),
      macFieldHasValue(node.flags), macSameUTF8(scene.text(field.nodeId), original)
    else { return }
    field.lastAuthoredValue = original
  }

  private func listens(_ field: any MacTextDraft) -> Bool {
    let hints: ExactSceneFieldHints? = field.host?.snapshot?.row(field.nodeId, .fieldhints)
    return (hints?.editor_events ?? 0) & 8 != 0
  }

  /// Keeps the text before an input method changes it.
  func keep(_ field: (any MacTextDraft)?, _ editor: NSTextView) {
    guard let field, !(field is NSSecureTextField), listens(field) else { return }
    let text = editor.string
    if text != draft.editor.text {
      earlier = draft
      DispatchQueue.main.async { [weak self] in self?.earlier = nil }
    }
    draft = (ComposedDraft(text: text, selection: editor.selectedRange()), field.draftText)
  }

  /// Tells the app of the start, and answers whether it did.
  func begin(
    _ field: (any MacTextDraft)?, _ editor: NSTextView, _ head: Int, _ tail: Int,
    _ generation: UInt32
  ) -> Bool {
    guard let field, let host = field.host, listens(field) else { return false }
    original = field.lastAuthoredValue
    let shown = editor.string
    let before = shown == draft.editor.text ? earlier ?? draft : draft
    let data = before.editor.replaced(in: shown, head: head, tail: tail)
    let heard = host.postComposition(
      field, generation, .compositionstart, data == nil ? field.lastAuthoredValue : before.value,
      data ?? "")
    // The input method is still marking the text. The page changes after that.
    if heard { DispatchQueue.main.async { [weak host] in host?.take() } }
    return heard
  }
}

extension MacSingleLine {
  /// AppKit reports the end of the edit both when a line becomes read-only and when it becomes
  /// editable again, and leaves the editor to it. Hold that report back, because the page does not
  /// take the text of a read-only line, and send the text afterwards.
  func changeEditable(_ editable: Bool) {
    guard editable != isEditable else { return }
    if confirmMarkedText(activeEditor) { composition.interrupt() }
    writingValue = true
    isEditable = editable
    writingValue = false
    if editable { resumeDraft() }
  }
}
