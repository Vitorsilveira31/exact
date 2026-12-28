// Only a placed button that opens a menu keeps the nodes its rows depend on.
private final class MacBarSubmenu: NSMenu {
  var observed = Set<UInt32>()
  var root: UInt32 = 0
  var generation: UInt32 = 0
}

private struct MacBarRow: Equatable {
  let generation: UInt32
  let chords: [MacKeyChord]
  var chord: MacKeyChord? { macMenuChord(chords) }
}

extension MacMenuHost {
  @MainActor func syncSubmenus(
    _ snapshot: Snapshot, changed: Set<UInt32>?, removed: [UInt32]
  ) -> Bool {
    var keysChanged = false
    for (id, item) in mounted {
      if let changed, !changed.contains(id) {
        if let menu = item.submenu as? MacBarSubmenu {
          if menu.observed.isDisjoint(with: changed) && menu.observed.isDisjoint(with: removed) {
            continue
          }
        } else if macSubmenu(snapshot, id) == nil {
          continue
        }
      }
      var observed = Set<UInt32>()
      if syncSubmenu(item, snapshot, [], &observed) { keysChanged = true }
      (item.submenu as? MacBarSubmenu)?.observed = observed
    }
    return keysChanged
  }

  // Keep the menu and its unchanged rows mounted while AppKit tracks a selection.
  @MainActor private func syncSubmenu(
    _ owner: NSMenuItem, _ snapshot: Snapshot, _ ancestors: Set<UInt32>,
    _ observed: inout Set<UInt32>
  ) -> Bool {
    guard let root = macSubmenu(snapshot, UInt32(owner.tag)), !ancestors.contains(root),
      let node = snapshot.node(root)
    else {
      guard owner.submenu != nil else { return false }
      owner.submenu = nil
      return true
    }
    let menu = owner.submenu as? MacBarSubmenu ?? MacBarSubmenu(title: owner.title)
    var changed = false
    if menu.root != root || menu.generation != node.generation {
      menu.removeAllItems()
      menu.root = root
      menu.generation = node.generation
      changed = true
    }
    if owner.submenu == nil {
      menu.autoenablesItems = false
      owner.submenu = menu
    }
    if menu.title != owner.title { menu.title = owner.title }
    let path = ancestors.union([root])
    let nodes = snapshot.subtree([root])
    observed.formUnion(nodes)
    let rows = collectAppContextMenuItems(snapshot, root, submenus: true, nodes: nodes)
    var index = 0
    var group: UInt32?
    func current() -> NSMenuItem? {
      index < menu.numberOfItems ? menu.item(at: index) : nil
    }
    // A deletion must not displace all the rows after it.
    var existing: [Int: NSMenuItem] = [:]
    if menu.numberOfItems > 0 {
      let ids = Set(rows.map { Int($0.nodeId) })
      for old in menu.items where old.representedObject is MacBarRow {
        if ids.contains(old.tag) {
          existing[old.tag] = old
        } else {
          menu.removeItem(old)
          changed = true
        }
      }
    }
    for row in rows {
      if row.nodeId == 0 {
        if current()?.isSeparatorItem != true { menu.insertItem(.separator(), at: index) }
        index += 1
        continue
      }
      while current()?.isSeparatorItem == true { menu.removeItem(at: index) }
      let oldHeader = current()?.representedObject == nil ? current() : nil
      if let header = macMenuHeader(snapshot, row.nodeId, &group, oldHeader) {
        if oldHeader == nil { menu.insertItem(header, at: index) }
        index += 1
      } else if oldHeader != nil {
        menu.removeItem(at: index)
      }
      guard let node = snapshot.node(row.nodeId) else { continue }
      let keys = snapshot.sideText(row.nodeId, .shortcut)
      let chords = keys.split(whereSeparator: \.isWhitespace).compactMap {
        MacKeyChord.parse(String($0))
      }
      let link = MacBarRow(generation: node.generation, chords: chords)
      let item: NSMenuItem
      let old = existing[Int(row.nodeId)]
      if let old, old.representedObject as? MacBarRow == link {
        item = old
        if old !== current() {
          menu.removeItem(old)
          menu.insertItem(old, at: index)
        }
      } else {
        if let old { menu.removeItem(old) }
        item = NSMenuItem(
          title: row.title, action: #selector(handleProjectedMenuItem(_:)), keyEquivalent: "")
        item.target = self
        item.tag = Int(row.nodeId)
        item.keyEquivalentModifierMask = link.chord?.modifiers ?? []
        item.representedObject = link
        menu.insertItem(item, at: index)
        watchMacListMenu(self, menu, row.nodeId)
        changed = true
      }
      row.applyLabel(item)
      let help = macAdvisoryTitle(snapshot, row.nodeId)
      if item.toolTip != help { item.toolTip = help }
      let enabled =
        row.enabled && host?.hasCommandLayout(node, in: snapshot) == true
        && snapshotEffectRow(snapshot, row.nodeId)?.interactive != 0
      if item.isEnabled != enabled {
        item.isEnabled = enabled
        changed = true
      }
      let state: NSControl.StateValue = row.checked ? .on : .off
      if item.state != state { item.state = state }
      if syncSubmenu(item, snapshot, path, &observed) { changed = true }
      index += 1
    }
    while menu.numberOfItems > index {
      menu.removeItem(at: index)
      changed = true
    }
    return changed
  }
}

@MainActor func macSubmenuKeys(_ item: NSMenuItem, _ register: (MacKeyChord, NSMenuItem) -> Void) {
  guard let menu = item.submenu as? MacBarSubmenu else { return }
  for child in menu.items {
    guard let row = child.representedObject as? MacBarRow else { continue }
    for chord in row.chords { register(chord, child) }
    macSubmenuKeys(child, register)
  }
}

func macSubmenuDisplays(_ item: NSMenuItem, _ chord: MacKeyChord) -> Bool {
  guard let row = item.representedObject as? MacBarRow else { return true }
  return row.chord == chord
}

func macSubmenuAttached(
  _ item: NSMenuItem, _ host: SessionView, _ snapshot: Snapshot, _ main: NSMenu
) -> Bool {
  var row = item
  while let menu = row.menu as? MacBarSubmenu {
    guard let link = row.representedObject as? MacBarRow, row.isEnabled,
      snapshot.node(UInt32(row.tag))?.generation == link.generation,
      snapshot.node(menu.root)?.generation == menu.generation,
      let parent = row.parent, parent.isEnabled,
      let id = UInt32(exactly: parent.tag), let opener = snapshot.node(id),
      opener.flags & SceneFlag.disabled == 0,
      !snapshot.inert(id) || macBarShortcut(snapshot, opener),
      host.hasCommandLayout(opener, in: snapshot),
      snapshotEffectRow(snapshot, id)?.interactive != 0,
      macSubmenu(snapshot, id) == menu.root
    else { return false }
    row = parent
  }
  return row.menu?.supermenu === main
}
