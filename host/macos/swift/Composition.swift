import AppKit

// AppKit announces marked edits through the selection. A cancellation
// can remove the range without sending a text change.
@MainActor final class MacComposition: NSObject {
  private weak var field: (any MacTextDraft)?
  private weak var editor: NSTextView?
  private var generation: UInt32 = 0
  /// The surroundings of the marked range, and whether the app heard the start.
  private var marked: (prefix: Int, suffix: Int, heard: Bool)?
  private var start = MacCompositionStart()
  var active: Bool { marked != nil }

  var cancelled: Bool {
    guard let marked, let editor else { return false }
    return editor.string.utf16.count == marked.prefix + marked.suffix
  }

  func focus(_ field: any MacTextDraft, _ editor: NSTextView?) {
    guard let editor, let generation = field.host?.compositionGeneration(field) else { return }
    if self.editor === editor && self.generation == generation { return }
    stop()
    self.field = field
    self.editor = editor
    self.generation = generation
    NotificationCenter.default.addObserver(
      self, selector: #selector(changed), name: NSTextView.didChangeSelectionNotification,
      object: editor)
    changed()
  }

  func stop() {
    NotificationCenter.default.removeObserver(self)
    editor = nil
    marked = nil
  }

  @objc private func changed() {
    guard let editor else { return }
    let range = editor.markedRange()
    if range.length > 0 && range.location != NSNotFound {
      // During unmarking AppKit can report the old range against a buffer
      // that already lost the candidate.
      let tail = editor.string.utf16.count - NSMaxRange(range)
      guard tail >= 0 else { return }
      if marked == nil {
        marked = (range.location, tail, false)
        let heard = start.begin(field, editor, range.location, tail, generation)
        marked?.heard = heard
      }
      guard let field, let host = field.host, !field.changeOnly, !field.writingValue,
        marked?.prefix == range.location, marked?.suffix == tail
      else { return }
      let text = field.draftText
      if !macSameUTF8(text, field.lastAuthoredValue), host.deliverMarked(field, generation, text) {
        field.pendingValue = nil
        field.lastAuthoredValue = text
      }
    } else if marked == nil {
      start.keep(field, editor)
    } else {
      // unmarkText first removes the candidate, then inserts the confirmed text.
      DispatchQueue.main.async { [weak self, weak editor] in
        guard let self, let editor, editor === self.editor, editor.markedRange().length == 0 else {
          return
        }
        guard self.active else { return }
        if let area = editor as? SceneTextAreaView {
          area.publishEdit()
        } else {
          self.field?.publishDraftChange()
        }
      }
    }
  }

  /// The app disables the editor, or makes it read-only. It hears the end if it heard the start.
  func interrupt() {
    let heard = marked?.heard == true
    if heard, let field { start.interrupt(field) }
    if let complete = take(), heard { DispatchQueue.main.async(execute: complete) }
  }

  func take() -> (() -> Void)? {
    guard let marked, let field, let editor else { return nil }
    self.marked = nil
    // Inline images occupy one editor position but expand in the draft.
    let data = String(editor.string.utf16.dropFirst(marked.prefix).dropLast(marked.suffix)) ?? ""
    let text = field.draftText
    // A conversion gives the binding a new edit to transform. A cancellation
    // keeps the pending app write, and a clear always survives confirmation.
    if !field.changeOnly, !data.isEmpty, field.pendingValue?.isEmpty == false,
      !macSameUTF8(text, field.lastAuthoredValue)
    {
      field.pendingValue = nil
    }
    start.keep(field, editor)
    return { [generation] in
      let host = marked.heard ? field.compositionOwner : field.host
      host?.deliverComposition(field, generation, text, data, heard: marked.heard)
      if let pending = field.pendingValue { field.applyControlledValue(pending) }
    }
  }
}

extension SessionView {
  func compositionGeneration(_ field: any MacTextDraft, heard: Bool = false) -> UInt32? {
    let id = field.nodeId
    guard !retired, heard ? field.compositionOwner === self : mounts(field),
      let scene = snapshot, let node = scene.node(id),
      heard || !field.changeOnly || observesComposition(scene, id),
      heard || acceptsMacEditor(node, scene)
    else { return nil }
    return node.generation
  }

  func deliverMarked(_ field: any MacTextDraft, _ generation: UInt32, _ text: String) -> Bool {
    guard readsField(field.nodeId), postMarked(field, generation, text) else {
      return false
    }
    // Let AppKit finish setting the marked range before an action can replace the editor.
    DispatchQueue.main.async { [weak self] in self?.take() }
    return true
  }
}
