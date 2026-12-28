import AppKit

@MainActor private func textName(_ draft: MacTextDraft?) -> [UInt32]? {
  guard let draft, !(draft is NSSecureTextField),
    let generation = draft.host?.snapshot?.node(draft.nodeId)?.generation
  else { return nil }
  return EditorText.name(draft, draft.nodeId, generation, draft.draftText)
}

@MainActor func macTextChanged(_ draft: MacTextDraft?) {
  if let draft { EditorText.changed(draft, draft.draftText) }
}

extension MacSelectionWatch {
  fileprivate var draft: MacTextDraft? {
    (editor as? MacTextDraft) ?? (owner as? MacTextDraft)
  }
}

@MainActor func macTextChanged(_ watch: MacSelectionWatch) { macTextChanged(watch.draft) }

/// The word that a selection event adds for a `TextRange`.
@MainActor func macTextName(_ watch: MacSelectionWatch) -> String {
  textName(watch.draft).map { " " + RangeCommit.word($0) } ?? ""
}

/// The app receives the selection of the field that a selection action follows, also when a person
/// presses the button in the page.
@MainActor func addMacPressRange(_ host: SessionView, _ button: UInt32, to value: inout String) {
  guard let editor = host.snapshot?.selectionEditor(before: button),
    let field = appSearchField(host, editor) ?? host.views[editor]
  else { return }
  let area = (field as? SceneTextAreaScroll)?.documentView as? SceneTextAreaView
  guard let draft = (area ?? field) as? MacTextDraft, let name = textName(draft) else { return }
  let shown: NSTextView? = area ?? (field as? NSTextField)?.currentEditor() as? NSTextView
  let range = shown.map(draft.sourceSelection) ?? draft.selectionWatch.saved ?? NSRange()
  value += " \(RangeCommit.words(range, name))"
}

struct MacRangeCommits {
  private var pending: RangeCommit?

  @MainActor mutating func consume(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) -> Bool {
    RangeCommit.consume(&pending, kind, arg) {
      Self.answer(host, $0.ticket, Self.commit(host, $0))
    }
  }

  @MainActor private static func commit(_ host: SessionView, _ commit: RangeCommit) -> String {
    guard !host.retired, let field = appSearchField(host, commit.node) ?? host.views[commit.node],
      let window = macInputWindow(host)
    else { return "stale" }
    let area = (field as? SceneTextAreaScroll)?.documentView as? SceneTextAreaView
    guard let draft = (area ?? field) as? MacTextDraft else { return "stale" }
    // The focus that an edit of a line needs would also end the composition of another field.
    let composed: NSTextView? =
      area ?? (commit.replacement == nil ? nil : window.firstResponder as? NSTextView)
    guard !draft.composition.active, composed?.hasMarkedText() != true else { return "composing" }
    let text = draft.draftText
    guard let name = textName(draft), name[...] == commit.name else { return "stale" }
    guard let scene = host.snapshot, let node = scene.node(commit.node), draft.isEditable,
      host.acceptsMacEditor(node, scene), node.flags & SceneFlag.fieldReadonly == 0
    else { return "readonly" }
    guard commit.edit(text, selected: NSRange(), singleLine: false) != nil else {
      return "invalid"
    }
    guard commit.replacement != nil else {
      return "current \(RangeCommit.words(commit.range, name))"
    }
    var editor: NSTextView? = area ?? (field as? NSTextField)?.currentEditor() as? NSTextView
    // AppKit gives a line an editor, and with it an undo step, only while it has the focus.
    if area == nil {
      let caret = editor == nil ? draft.selectionWatch.saved ?? commit.range : nil
      guard host.focusMacNodeById(commit.node, notifyEngine: true) else { return "readonly" }
      guard !host.retired, field.window === window, textName(draft)?[...] == commit.name else {
        return "stale"
      }
      editor = (field as? NSTextField)?.currentEditor() as? NSTextView
      // The focus has selected the whole line.
      if let caret { editor?.setSelectedRange(caret) }
    }
    guard let editor,
      let edit = commit.edit(
        text, selected: draft.sourceSelection(editor), singleLine: area == nil)
    else { return "readonly" }
    edit.replaceFocused(host, field, editor)
    return commit.applied(edit, text, draft.draftText, textName(draft))
  }

  /// The edit's own input event is on its way already. Try again while the host cannot post.
  @MainActor private static func answer(_ host: SessionView, _ ticket: UInt64, _ value: String) {
    guard !host.retired, let session = host.session else { return }
    if let scene = host.snapshot, let root = scene.order.first, let node = scene.node(root) {
      let target = ExactSceneTarget(
        revision: scene.header.revision, node: root, generation: node.generation)
      let kind = SceneNativeEvent.rangecommit.rawValue
      if postAppNativeEventWithRequest(session, target, kind, ticket, value, scene) {
        return host.take()
      }
    }
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(16)) { [weak host] in
      if let host { answer(host, ticket, value) }
    }
  }
}

extension MacTextDraft {
  fileprivate func sourceSelection(_ editor: NSTextView) -> NSRange {
    var range = editor.selectedRange()
    _ = (editor as? MacSelectionSource)?.sourceForSelection(&range)
    return range
  }
}
