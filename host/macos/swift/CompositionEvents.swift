extension SessionView {
  func observesComposition(_ scene: Snapshot, _ id: UInt32) -> Bool {
    let hints: ExactSceneFieldHints? = scene.row(id, .fieldhints)
    return (hints?.editor_events ?? 0) & 10 != 0
  }

  func postMarked(_ field: any MacTextDraft, _ generation: UInt32, _ text: String) -> Bool {
    postComposition(field, generation, .markedinput, text, "")
  }

  func postComposition(
    _ field: any MacTextDraft, _ generation: UInt32, _ kind: SceneNativeEvent, _ value: String,
    _ data: String, heard: Bool = false
  ) -> Bool {
    flushPendingFocusOut()
    guard compositionGeneration(field, heard: heard) == generation, let session, let snapshot else {
      return false
    }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: field.nodeId, generation: generation)
    let request = UInt64(data.utf8.count) << 1 | (field is NSSecureTextField ? 1 : 0)
    let delivered = postAppNativeEventWithRequest(
      session, target, kind.rawValue, request, data + value, snapshot)
    if !delivered && !macCoreOffMain { take() }
    return delivered
  }

  func deliverComposition(
    _ field: any MacTextDraft, _ generation: UInt32, _ value: String, _ data: String, heard: Bool
  ) {
    guard heard || snapshot.map({ observesComposition($0, field.nodeId) }) == true else { return }
    if postComposition(field, generation, .compositionend, value, data, heard: heard) {
      if macCoreOffMain, field.pendingValue != nil {
        pendingCompletions.fields[field.nodeId] = .init(field: field, generation: generation)
        field.pendingValue = nil
      }
      take()
    }
  }
}

// A completion may publish another field or no scene at all. Reconcile the
// original mount with its latest binding once the worker covers the edit.
struct MacPendingCompletions {
  struct Pending {
    weak var field: (any MacTextDraft)?
    let generation: UInt32
  }

  var fields = [UInt32: Pending]()

  @MainActor func retry(_ host: SessionView) {
    guard let scene = host.snapshot else { return }
    for (id, pending) in fields {
      if let node = scene.node(id), node.generation == pending.generation, let field = pending.field
      {
        // A disabled toolbar search shares its node with a hidden inline field.
        guard field.compositionOwner === host, macFieldSettled(host, node) else { continue }
        if macFieldHasValue(node.flags) { field.applyControlledValue(scene.text(id)) }
      }
      host.pendingCompletions.fields[id] = nil
    }
  }
}
