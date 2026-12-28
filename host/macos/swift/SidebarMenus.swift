import AppKit

/// A right click or a Control-click on a tab asks for its menu and leaves the selection alone.
extension MacTabList {
  override func rightMouseDown(with event: NSEvent) {
    if !openMenu(event) { super.rightMouseDown(with: event) }
  }

  override func mouseDown(with event: NSEvent) {
    if !event.modifierFlags.contains(.control) || !openMenu(event) { super.mouseDown(with: event) }
  }

  private func openMenu(_ event: NSEvent) -> Bool {
    guard let sidebar = delegate as? MacTabSidebar, sidebar.host.isWindowKey,
      sidebar.host.window === window, let tab = sidebar.target(at: event.locationInWindow)
    else { return false }
    let point = sidebar.host.convert(event.locationInWindow, from: nil)
    return requestAppContextMenu(sidebar.host, tab.node, point, event)
  }
}

/// The point in the row of a tab. Its view in the page is covered and has no size.
func macSidebarOffset(_ host: SessionView, _ id: UInt32, _ point: NSPoint) -> NSPoint? {
  MainActor.assumeIsolated {
    guard let sidebar = host.window?.contentViewController as? MacTabSidebar,
      let tab = sidebar.target(at: point), tab.node == id
    else { return nil }
    return tab.offset
  }
}
