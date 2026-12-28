import AppKit

@MainActor func answerMacSelection(
  _ host: SessionView, _ ticket: UInt32, _ id: UInt32, _ outcome: String
) {
  let read = { @MainActor [weak host] () -> FieldReading in
    guard let host, let field = MacSelectableField(host, id),
      var range = field.editor?.selectedRange() ?? field.draft.selectionWatch.saved
    else { return .unavailable }
    guard field.editor?.hasMarkedText() != true else { return .composing }
    _ = (field.editor as? MacSelectionSource)?.sourceForSelection(&range)
    return .holds(generation: field.row.generation, text: field.draft.draftText, range: range)
  }
  SelectionResult.answer(outcome, read) { [weak host] value in
    guard let host, !host.retired, let session = host.session else { return true }
    guard let scene = host.snapshot, let root = scene.order.first, let node = scene.node(root)
    else { return false }
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: root, generation: node.generation)
    guard
      postAppNativeEventWithRequest(
        session, target, SceneNativeEvent.revealend.rawValue, UInt64(ticket), value, scene)
    else { return false }
    host.take()
    return true
  }
}
