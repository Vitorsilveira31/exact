// The menu of the magnifying glass lists the app's own commands. AppKit keeps no query.
func isMacSearchCommand(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  guard let _: ExactSceneMenuCommand = snapshot.row(id, .menucommand) else { return false }
  let (placement, _, _) = decodeLenPrefixed3(snapshot.sideText(id, .menucommand))
  return macMenuPlacement(placement)?.search == true
}

/// The toolbar covers the page's header, so a command there is live while its page is.
func macHeaderSearchCommand(_ snapshot: Snapshot, _ node: ExactSceneNode) -> Bool {
  isAppToolbarChromeNode(snapshot, node.node)
    && snapshot.acceptsTarget(node.node, generation: node.generation)
    && isMacSearchCommand(snapshot, node.node)
}

@MainActor func syncMacSearchMenu(
  _ host: SessionView, _ snapshot: Snapshot, _ item: NSToolbarItem?
) {
  guard let menus = host.menuHostStorage as? MacMenuHost,
    let field = (item as? NSSearchToolbarItem)?.searchField as? MacHeaderSearch
  else { return }
  func page(_ id: UInt32) -> UInt32? {
    var at = Int64(id)
    while at >= 0 {
      let node = UInt32(at)
      if node != 0, snapshot.entries.contains(where: { $0.node == node }) { return node }
      at = snapshot.parent(node)
    }
    return nil
  }
  // Another page in the window can have a search of its own.
  let shown = page(field.nodeId)
  let commands = menus.commands.values.compactMap(\.item).filter {
    $0.inSearch && [nil, shown].contains(page($0.nodeId))
  }
  let old = (field.searchMenuTemplate?.items ?? []).compactMap { $0.target as? MacSearchCommand }
  guard old.map(\.command) != commands else { return }
  guard !commands.isEmpty else {
    field.searchMenuTemplate = nil
    return
  }
  let menu = NSMenu()
  for command in commands {
    if command.startsSection && menu.numberOfItems > 0 { menu.addItem(.separator()) }
    let target = MacSearchCommand(menus, command)
    let item = menu.addItem(
      withTitle: command.title, action: #selector(MacSearchCommand.press), keyEquivalent: "")
    // The item keeps its target alive. AppKit reads some values of `tag` as its own rows.
    (item.target, item.representedObject) = (target, target)
    item.state = command.checked ? .on : .off
    item.toolTip = command.toolTip
  }
  field.searchMenuTemplate = menu
}

@MainActor final class MacSearchCommand: NSObject, NSMenuItemValidation {
  private weak var menus: MacMenuHost?
  let command: MacProjectedMenuItem

  init(_ menus: MacMenuHost, _ command: MacProjectedMenuItem) {
    self.menus = menus
    self.command = command
  }

  private var host: SessionView? {
    guard command.enabled, let menus, let host = menus.host, !host.retired, host.window != nil,
      host.snapshot?.acceptsTarget(command.nodeId, generation: command.generation) == true,
      menus.commands.values.contains(where: { $0.item == command })
    else { return nil }
    return host
  }

  func validateMenuItem(_ item: NSMenuItem) -> Bool { host != nil }

  @objc func press() {
    host?.flushPendingFocusOut()
    _ = host?.performAccessiblePress(command.nodeId)
  }
}
