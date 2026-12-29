import AppKit

/// Linked only with a menu whose button takes the keys of a list (LLP 1253.001 D1). The engine
/// keeps the keys of the last opening. An open menu presses with them, and any other press takes
/// the keys of its own moment first.
struct MacListMenus {
  /// The menu of the bar that took keys when it opened, and their list.
  fileprivate var opened: (menu: NSMenu, request: UInt64, list: UInt32, generation: UInt32)?
  /// The commands that the open menus disable.
  fileprivate var dimmed: [NSMenuItem] = []
  /// The command that a person chose from an open menu.
  fileprivate var chosen: UInt32?
  /// The context menu opened on the list and not on a row.
  var onList = false
}

private func takesListKeys(_ scene: Snapshot, _ id: UInt32) -> Bool {
  let command: ExactSceneMenuCommand? = scene.row(id, .menucommand)
  return (command?.flags ?? 0) & 4 != 0
}

private func holdsSelection(_ scene: Snapshot, _ list: UInt32) -> Bool {
  let authored: ExactSceneAuthored? = scene.row(list, .authored)
  return (authored?.state ?? 0) & macListSelectedMask != 0
}

/// The focused list, if this command is in its menu.
private func commandList(
  _ host: SessionView, _ scene: Snapshot, _ id: UInt32
) -> ExactSceneNode? {
  let focused = MainActor.assumeIsolated { macListKeyNode(macInputWindow(host)?.firstResponder) }
  guard let focused, let menu = snapshotContextMenuTarget(scene, focused),
    sequence(first: id, next: { UInt32(exactly: scene.parent($0)) }).contains(menu)
  else { return nil }
  return scene.node(focused)
}

/// Whether the open menu of the bar has the keys for this command.
private func opened(
  _ menus: MacMenuHost, _ host: SessionView, _ scene: Snapshot, _ id: UInt32
) -> Bool {
  guard let open = menus.lists.opened, open.request == menus.menuRequest,
    let list = commandList(host, scene, id)
  else { return false }
  return list.node == open.list && list.generation == open.generation
}

/// A command of a list needs its list focused, with a selected row.
func macListAllows(_ menus: MacMenuHost, _ scene: Snapshot, _ id: UInt32) -> Bool {
  guard takesListKeys(scene, id), let host = menus.host else { return true }
  return opened(menus, host, scene, id)
    || commandList(host, scene, id).map { holdsSelection(scene, $0.node) } == true
}

/// Called right before a press, so the engine reads the two in order. A result ends the press:
/// `true` if it waits for the keys before it, which can move the selection.
@MainActor func takeMacListKeys(
  _ host: SessionView, _ scene: Snapshot, _ command: ExactSceneNode, shortcut: Bool
) -> Bool? {
  let id = command.node
  guard takesListKeys(scene, id) else { return nil }
  guard let menus = host.menuHostStorage as? MacMenuHost else { return false }
  if menus.lists.chosen == id { return nil }
  guard let list = commandList(host, scene, id), holdsSelection(scene, list.node) else {
    return false
  }
  if shortcut && host.shortcutInput.holdPress(host, id, command.generation) { return true }
  return menus.captureKeys(of: list, scene) ? nil : false
}

/// Press with the keys that the menu took when it opened.
func pressMacMenuItem(_ menus: MacMenuHost, _ id: UInt32) {
  menus.lists.chosen = id
  defer { menus.lists.chosen = nil }
  _ = menus.host?.performAccessiblePress(id)
}

/// `false` leaves the item to the usual press.
func pressMacBarItem(_ menus: MacMenuHost, _ id: UInt32) -> Bool {
  guard menus.lists.opened != nil, let host = menus.host, let scene = host.snapshot,
    takesListKeys(scene, id)
  else { return false }
  let valid = opened(menus, host, scene, id)
  menus.lists.opened = nil
  if valid { pressMacMenuItem(menus, id) }
  return true
}

/// A click on the list beside its rows takes the selection, and there can be none.
func macListMenuEmpty(_ scene: Snapshot, _ list: UInt32?, _ id: UInt32) -> Bool {
  list.map { !holdsSelection(scene, $0) } == true && takesListKeys(scene, id)
}

func watchMacListMenu(_ menus: MacMenuHost, _ menu: NSMenu, _ id: UInt32) {
  if let scene = menus.host?.snapshot, takesListKeys(scene, id) { menu.delegate = menus }
}

func unwatchMacListMenu(_ menus: MacMenuHost, _ menu: NSMenu?) {
  if menu?.delegate === menus { menu?.delegate = nil }
}

extension MacMenuHost {
  fileprivate func captureKeys(of list: ExactSceneNode, _ scene: Snapshot) -> Bool {
    guard let session = host?.session else { return false }
    // The keys of an open context menu are gone.
    menuRequest += 1
    context = nil
    let target = ExactSceneTarget(
      revision: scene.header.revision, node: list.node, generation: list.generation)
    let delivered = postAppNativeEventWithRequest(session, target, 18, 0, "", scene)
    if !delivered && !macCoreOffMain { host?.take() }
    return delivered
  }

  @objc(menuWillOpen:) func menuWillOpen(_ menu: NSMenu) {
    guard let bar = NSApp.mainMenu,
      sequence(first: menu, next: \.supermenu).contains(where: { $0 === bar }),
      let host, let scene = host.snapshot
    else { return }
    if menu.supermenu === bar { lists.opened = nil }
    var list: ExactSceneNode?
    for item in menu.items where item.target === self {
      guard item.isEnabled, let id = UInt32(exactly: item.tag), takesListKeys(scene, id)
      else { continue }
      if !validateMenuItem(item) {
        item.isEnabled = false
        lists.dimmed.append(item)
      } else if !opened(self, host, scene, id) {
        list = commandList(host, scene, id)
      }
    }
    guard let list, captureKeys(of: list, scene) else { return }
    host.take()
    lists.opened = (menu, menuRequest, list.node, list.generation)
  }

  func listMenuClosed(_ menu: NSMenu) {
    // A shortcut needs an enabled item in a submenu, and each opening checks again.
    for item in lists.dimmed where item.menu === menu { item.isEnabled = true }
    lists.dimmed.removeAll { $0.menu === menu || $0.menu == nil }
    guard let open = lists.opened, open.menu === menu else { return }
    // AppKit sends the choice after this call. The default mode runs once its tracking ends.
    perform(#selector(forgetKeys), with: NSNumber(value: open.request), afterDelay: 0)
  }

  @objc private func forgetKeys(_ request: NSNumber) {
    if lists.opened?.request == request.uint64Value { lists.opened = nil }
  }
}
