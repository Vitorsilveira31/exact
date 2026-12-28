import AppKit
import Foundation

extension Snapshot {
  /// Whether a page that no entry names is on the screen. It can stay mounted and hidden.
  func showsOutsideStack(_ page: UInt32) -> Bool {
    let boxes = sequence(first: page) { UInt32(exactly: self.parent($0)) }
    return !entries.contains { $0.node == page } && !boxes.contains(where: displayNone)
  }

  var hasHiddenRoots: Bool { !hiddenRoots.isEmpty }

  // The document can carry all its rows through a change of top clearance.
  // Keep a single native anchor without giving each direct row a view.
  private func scrollColumn(_ id: UInt32) -> Bool {
    guard let port = UInt32(exactly: exact_snapshot_parent(raw, id)),
      exact_snapshot_node(raw, port)?.pointee.kind == SceneKind.scroll.rawValue,
      firstChild(port, only: true) == id
    else { return false }
    return childCount(id) > 1
  }

  private func hasLabel(_ id: UInt32) -> Bool {
    exact_snapshot_row(raw, SceneTable.label.rawValue, UInt64(id)) != nil && !name(id).isEmpty
  }

  func isAccessibilityHidden(_ id: UInt32) -> Bool {
    inert(id) || hiddenByAuthor(id)
  }

  func hiddenByAuthor(_ id: UInt32) -> Bool {
    guard hasHiddenRoots else { return false }
    var at = Int64(id)
    while at >= 0 {
      let cur = UInt32(at)
      if hiddenRoots.contains(cur) { return true }
      at = exact_snapshot_parent(raw, cur)
    }
    return false
  }

  func tier(_ n: ExactSceneNode) -> SceneTier {
    // A native caption has a single accessible face. Child views would expose
    // its title twice or report a competing size for its image.
    if n.width == 0, n.height == 0, n.kind == SceneKind.text.rawValue || isImageSceneKind(n.kind) {
      var at = exact_snapshot_parent(raw, n.node)
      while let owner = UInt32(exactly: at), let ancestor = exact_snapshot_node(raw, owner)?.pointee
      {
        if ancestor.kind == SceneKind.button.rawValue { return .nothing }
        if ancestor.width > 0 || ancestor.height > 0 { break }
        at = exact_snapshot_parent(raw, owner)
      }
    }
    let isBox = n.kind == SceneKind.box.rawValue
    if n.tier == .view || (isBox && MacHeaderFace.pins(n)) { return .view }
    let live = seenTables
    let base = baseTier(n, live)
    if base != .view && isBox {
      if live & SceneTable.authoredBit != 0 {
        let role = role(n.node)
        // The compiler hides the texts it joins into a name, so only this box can say them.
        if role == .listbox || macCollectionRole(role) || macosHasHeading && role == .heading
          || macTabContainer(role)
          || role != .none && hasLabel(n.node) || macWindowRegion(self, n.node).hits
        {
          return .view
        }
      }
      if macosHasScroll && base == .nothing && scrollColumn(n.node) { return .view }
      if (live & SceneTable.advisoryTitleBit != 0 && macHasTitle(self, n.node))
        || ((n.flags & SceneFlag.nativeContextMenu != 0 || live & SceneTable.contextMenuBit != 0)
          && appContextTarget(self, n))
        || n.flags & SceneFlag.nativeHover != 0
        || (live & SceneTable.pointerTargetBit != 0 && macHasPointerTarget(self, n.node))
        || macKeepsEditor(self, n.node)
      {
        return .view
      }
    }
    return base
  }

  // Return the subtrees whose descendants may inherit different visibility.
  func apply(_ revision: Revision) throws -> [UInt32] {
    // A menu-only button has no box, so hiding its parent need not change the button's frame.
    var displayChanges: [UInt32] = []
    if macosHasMenuOnly && revision.header.whole == 0 {
      for row in revision.roles
      where (row.state & macDisplayNoneMask != 0) != displayNone(row.node) {
        displayChanges.append(row.node)
      }
      for row in revision.removals where row.table == SceneTable.authored.rawValue {
        let id = UInt32(truncatingIfNeeded: row.key)
        if displayNone(id) { displayChanges.append(id) }
      }
    }
    try applyRows(revision)
    let hidden = sceneApplyHiddenRoots(
      revision, exact_revision_header(revision.raw)!, into: &hiddenRoots)
    return displayChanges.isEmpty ? hidden : hidden + displayChanges
  }
}

@inline(__always) private func macCollectionRole<T>(_: T) -> Bool { false }
