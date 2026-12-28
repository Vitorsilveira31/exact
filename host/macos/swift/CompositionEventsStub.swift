// A string binding reads the same draft without linking the event record.
extension SessionView {
  func observesComposition(_ scene: Snapshot, _ id: UInt32) -> Bool { false }

  func postMarked(_ field: any MacTextDraft, _ generation: UInt32, _ text: String) -> Bool {
    flushPendingFocusOut()
    guard compositionGeneration(field) == generation, let session, let snapshot else {
      return false
    }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: field.nodeId, generation: generation)
    return postAppText(session, target, text, snapshot)
  }

  func deliverComposition(
    _ field: any MacTextDraft, _ generation: UInt32, _ value: String, _ data: String, heard: Bool
  ) {}
}
