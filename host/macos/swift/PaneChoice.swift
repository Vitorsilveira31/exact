import AppKit

@inline(__always) func macPaneHidden(_ entry: ExactSceneEntry) -> Bool { entry.paneHidden }

/// The page that takes the focus of a pane that hides, if the focus was in it.
func macPaneSuccessor(
  _ entries: [ExactSceneEntry], _ visible: Set<UInt32>, _ focused: (UInt32) -> Bool
) -> UInt32? {
  guard let pane = entries.first(where: { $0.paneHidden && focused($0.node) }) else { return nil }
  return entries.first { $0.outlet == pane.outlet && visible.contains($0.node) }?.node
}

/// A page as its own target takes the focus at its first stop, or else in the window's content.
@MainActor func enterMacPage(_ host: SessionView, _ page: UInt32, _ target: UInt32) -> Bool {
  guard page == target, let scene = host.snapshot, let root = host.views[page],
    let owner = root.window
  else { return false }
  let stop = host.contentStop(beside: page, in: scene, owner, forward: true)
  if let stop, stop.isDescendant(of: root), owner.makeFirstResponder(stop) { return true }
  host.restoreRootResponder()
  return true
}

/// Keeps each split's choice while the worker's queue is full.
@MainActor final class AppPaneChoice {
  private var waiting: [UInt32: Bool] = [:]

  /// The scene does not show a waiting choice yet. A second press takes it back.
  func hides(_ pane: ExactSceneEntry) -> Bool { waiting[pane.route] ?? pane.paneHidden }

  func toggle(_ host: SessionView, _ pane: ExactSceneEntry) {
    waiting[pane.route] = !hides(pane)
    if send(host) { host.take() }
  }

  func retry(_ host: SessionView) { _ = send(host) }

  private func send(_ host: SessionView) -> Bool {
    guard let session = host.session else { return false }
    var taken = false
    for (route, hidden) in waiting {
      let result = macSetSplitWidth(session, route, hidden ? 0 : .max)
      if result == -2 { break }
      waiting[route] = nil
      taken = taken || result > 0
    }
    return taken
  }
}

// The person hides the first column of the split in the key window, and shows it again.
extension SessionView: NSUserInterfaceValidations {
  // One column has no pane to hide.
  private var splitPane: ExactSceneEntry? {
    guard let snapshot else { return nil }
    return snapshot.entries.last { entry in
      guard entry.modal_group == 0, entry.column == 0 else { return false }
      if entry.paneHidden { return true }
      guard routeRoots.visible.contains(entry.node), let page = views[entry.node] else {
        return false
      }
      return page.frame.width < placement(entry.outlet, in: snapshot).frame.width
    }
  }

  // Tabs in a sidebar keep the command.
  private func tabSidebar(_ item: Any?) -> NSSplitViewController? {
    guard let item = item as? NSValidatedUserInterfaceItem,
      let tabs = window?.contentViewController as? NSSplitViewController,
      tabs.validateUserInterfaceItem(item)
    else { return nil }
    return tabs
  }

  public func validateUserInterfaceItem(_ item: NSValidatedUserInterfaceItem) -> Bool {
    guard item.action == #selector(toggleSidebar) else { return true }
    if tabSidebar(item) != nil { return true }
    let pane = splitPane
    (item as? NSMenuItem)?.title = macMenuTitle(
      pane.map(paneChoice.hides) == true ? "Show Sidebar" : "Hide Sidebar")
    return pane != nil
  }

  @objc func toggleSidebar(_ sender: Any?) {
    if let tabs = tabSidebar(sender) { return tabs.toggleSidebar(sender) }
    if let pane = splitPane { paneChoice.toggle(self, pane) }
  }
}
