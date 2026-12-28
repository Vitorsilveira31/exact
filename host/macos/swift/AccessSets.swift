import AppKit

func macCollectionRole(_ role: SceneRole) -> Bool {
  role == .tree || role == .treeitem || role == .table || role == .grid || role == .row
}

func macCollectionElement(_ role: NSAccessibility.Role?) -> Bool {
  role == .outline || role == .table || role == .row
}

// Read the current ancestors even when moving a subtree leaves its rows unchanged.
class MacCollectionView: NSView {
  private weak var scene: Snapshot?
  private var id: UInt32 = 0
  private var disclosed: Bool?

  func clearMacCollection() {
    scene = nil
    disclosed = nil
  }

  fileprivate func applyCollection(_ snapshot: Snapshot, _ node: UInt32) {
    let role = snapshot.role(node)
    guard macCollectionRole(role) else {
      clearMacCollection()
      return
    }
    let authored: ExactSceneAuthored? = snapshot.row(node, .authored)
    let state = authored?.state ?? 0
    let next: Bool? =
      role != .treeitem
      ? nil
      : state & macTreeExpanded != 0 ? true : state & macTreeCollapsed != 0 ? false : nil
    let changed = id == node && disclosed != nil && next != nil && disclosed != next
    (scene, id, disclosed) = (snapshot, node, next)
    if changed {
      NSAccessibility.post(element: self, notification: .init(rawValue: "AXExpandedChanged"))
    }
  }

  private var facts: ExactSceneAccessSet? { scene?.row(id, .accessset) }

  private func count(_ value: UInt32?) -> Int {
    guard let value, value <= Int32.max, let role = scene?.role(id),
      role == .table || role == .grid
    else { return NSNotFound }
    return Int(value)
  }

  override func accessibilityRowCount() -> Int { count(facts?.rows) }
  override func accessibilityColumnCount() -> Int { count(facts?.columns) }

  override func accessibilityIndex() -> Int {
    guard let role = scene?.role(id), role == .row || role == .treeitem,
      let position = role == .row ? facts?.row : facts?.position, position > 0
    else { return NSNotFound }
    return Int(position) - 1
  }

  override func accessibilityDisclosureLevel() -> Int {
    guard let scene, scene.role(id) == .treeitem else { return NSNotFound }
    var level = 0
    var parent = scene.parent(id)
    while let ancestor = UInt32(exactly: parent) {
      let role = scene.role(ancestor)
      if role == .tree { break }
      if role == .treeitem { level += 1 }
      parent = scene.parent(ancestor)
    }
    return level
  }

  override func isAccessibilityDisclosed() -> Bool { disclosed == true }

  override func isAccessibilitySelectorAllowed(_ selector: Selector) -> Bool {
    switch selector {
    case #selector(accessibilityRowCount): return accessibilityRowCount() != NSNotFound
    case #selector(accessibilityColumnCount): return accessibilityColumnCount() != NSNotFound
    case #selector(NSView.accessibilityIndex): return accessibilityIndex() != NSNotFound
    case #selector(accessibilityDisclosureLevel): return scene?.role(id) == .treeitem
    case #selector(isAccessibilityDisclosed): return disclosed != nil
    default: return super.isAccessibilitySelectorAllowed(selector)
    }
  }
}

@MainActor func applyMacAccessSet(_ view: NSView, _ scene: Snapshot, _ id: UInt32) {
  (view as? MacCollectionView)?.applyCollection(scene, id)
}
