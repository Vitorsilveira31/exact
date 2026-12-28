extension PadKeys {
  // Only the down goes through shortcut lookup. A sheet can cover the owner before release.
  static func hold(_ name: String, _ host: SessionView, _ node: ExactSceneNode) -> Release? {
    let id = node.node
    let generation = node.generation
    let value = "\(name)\n\(name)\nfalse\nfalse"
    if node.flags & SceneFlag.fieldKey != 0 && !host.sendPadKey(id, value) { return nil }
    return { [weak host] in
      guard let host, host.snapshot?.node(id)?.generation == generation else { return }
      _ = host.sendPadKey(id, value + "\nup")
    }
  }
}
