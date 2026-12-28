/// The nearest `accent-color`, or else the app's own accent. Without either, the system's stays.
func macButtonAccent(_ snapshot: Snapshot, _ id: UInt32) -> (light: UInt32, dark: UInt32)? {
  var current: UInt32? = id
  while let node = current {
    if let scope: ExactSceneColourScope = snapshot.row(node, .colourscope) {
      switch SceneScopeAccent(rawValue: scope.accent) {
      case .rgba: return (scope.light, scope.dark)
      case .auto: return appAccent
      default: break
      }
    }
    current = UInt32(exactly: snapshot.parent(node))
  }
  return appAccent
}

/// A changed `accent-color` reaches the buttons below it, whose own rows stay the same.
@MainActor func retintMacButtons(_ host: SessionView, _ snapshot: Snapshot, _ revision: Revision) {
  var scopes = revision.scopes.map(\.node)
  for row in revision.removals where row.table == SceneTable.colourscope.rawValue {
    scopes.append(UInt32(truncatingIfNeeded: row.key))
  }
  guard !scopes.isEmpty else { return }
  for id in snapshot.subtree(scopes) {
    guard let control = host.views[id] as? SceneControlView else { continue }
    if let face = control.subviews.lazy.compactMap({ $0 as? MacButtonFace }).first {
      tintMacButton(face, snapshot, id)
    }
    if macHasMaterial(snapshot, id) {
      applyAppMaterialOnBox(control, id, snapshot, host, closed: false)
    }
  }
}
