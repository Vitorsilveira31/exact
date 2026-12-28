import AppKit

/// A toolbar button whose menu opens on a right click or a Control-click.
final class MacToolbarMenuButton: NSButton {
  override func rightMouseDown(with event: NSEvent) {
    if !openMenu(event) { super.rightMouseDown(with: event) }
  }

  override func mouseDown(with event: NSEvent) {
    if !event.modifierFlags.contains(.control) || !openMenu(event) { super.mouseDown(with: event) }
  }

  private func openMenu(_ event: NSEvent) -> Bool {
    // A sheet covers the page with a toolbar of its own, and menus open in the page's window.
    guard let host = (target as? MacToolbarHost)?.accepting(self), host.isWindowKey,
      host.window === window
    else { return false }
    let point = host.convert(event.locationInWindow, from: nil)
    return requestAppContextMenu(host, UInt32(clamping: tag), point, event)
  }
}
