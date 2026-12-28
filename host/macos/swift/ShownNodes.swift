// The scene keeps closed dialogs and covered routes.
extension Snapshot {
  /// The node and its ancestors, the node first.
  func path(_ id: UInt32) -> [UInt32] {
    var path = [id]
    while let next = UInt32(exactly: parent(path[path.count - 1])) { path.append(next) }
    return path
  }

  @MainActor func isShown(_ path: [UInt32], in host: SessionView) -> Bool {
    !isAccessibilityHidden(path[0])
      && !path.contains { displayNone($0) || isClosedAppDialog(host, $0, self) }
  }
}
