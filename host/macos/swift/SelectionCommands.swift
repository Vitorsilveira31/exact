import AppKit

typealias MacFieldSelection = MacSelectionWatch

extension SceneTextAreaView: MacSelectionSource {}

extension MacSelectionWatch {
  func focus(_ host: SessionView?, _ id: UInt32, _ field: NSView, _ editor: NSTextView?) {
    guard let host, let editor else { return }
    bind(host, id, field, editor)
    editor.restoreSavedRange(saved)
    selectionChanged()
  }
}

/// A field that a person could edit now: shown, enabled, and not behind a dialog.
@MainActor struct MacSelectableField {
  let row: ExactSceneNode
  let view: NSView
  let area: SceneTextAreaView?
  let editor: NSTextView?
  let draft: any MacTextDraft

  init?(_ host: SessionView, _ id: UInt32) {
    guard !host.retired, let scene = host.snapshot, let row = scene.node(id),
      host.acceptsMacEditor(row, scene),
      macModalDialog(host) == nil || isInsideOpenAppDialog(host, id, scene),
      let owner = macInputWindow(host),
      let view = appSearchField(host, id) ?? host.views[id], !view.isHiddenOrHasHiddenAncestor,
      view.window === owner
    else { return nil }
    let area = (view as? SceneTextAreaScroll)?.documentView as? SceneTextAreaView
    guard let draft = (area ?? view) as? MacTextDraft else { return nil }
    (self.row, self.view, self.area, self.draft) = (row, view, area, draft)
    editor = area ?? ((view as? NSTextField)?.currentEditor() as? NSTextView)
  }
}

// The acknowledged revision owns the batch, even if an earlier edit publishes a new scene.
struct MacFieldCommand {
  private var batch: UInt64?
  private var words = [UInt32]()
  private var ticket: UInt32?

  @MainActor mutating func consume(
    _ host: SessionView, _ kind: UInt32, _ arg: UInt32, _ edits: MacTextReplacement
  ) -> Bool {
    if batch == nil { batch = host.snapshot?.header.revision }
    if kind == 102 {
      ticket = arg
      return true
    }
    if Int(kind) != 67 + words.count {
      words.removeAll(keepingCapacity: true)
      guard kind == 67 else { return false }
    }
    if kind < 73 {
      words.append(arg)
      return true
    }
    let id = words[0]
    let apply = { @MainActor [self] (host: SessionView, accepted: Bool) in
      let outcome = accepted ? select(host, arg, edits) : "unavailable"
      if let ticket { answerMacSelection(host, ticket, id, outcome) }
    }
    if !host.routeSheets.holdSelection(host, id, apply) { apply(host, true) }
    ticket = nil
    words.removeAll(keepingCapacity: true)
    return true
  }

  @MainActor private func select(_ host: SessionView, _ arg: UInt32, _ edits: MacTextReplacement)
    -> String
  {
    let id = words[0]
    let revision = UInt64(words[2]) | UInt64(words[3]) << 32
    guard arg <= 2, revision == batch, let field = MacSelectableField(host, id),
      field.row.generation == words[1],
      edits.owns(id, field.row.generation) || macFieldSettled(host, field.row)
    else { return "unavailable" }
    let (area, editor, draft) = (field.area, field.editor, field.draft)
    guard editor?.hasMarkedText() != true else { return "composing" }
    let value = draft.draftText as NSString
    func boundary(_ offset: UInt32) -> Int {
      let n = min(Int(offset), value.length)
      return n > 0 && n < value.length && UTF16.isTrailSurrogate(value.character(at: n))
        ? n - 1 : n
    }
    let end = boundary(words[5])
    let source = NSRange(min(end, boundary(words[4]))..<end)
    let project = area?.editorRange(forSourceRange:) ?? { @MainActor range in range }
    guard let range = project(source) else { return "unavailable" }
    draft.selectionWatch.bind(host, id, field.view, editor)
    editor?.setSelectedRange(range)
    draft.selectionWatch.selected(
      range, direction: arg == 2 ? "backward" : arg == 1 ? "forward" : "none")
    return "selected"
  }
}
