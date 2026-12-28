import AppKit

/// Shows a toolbar or takes it away, and keeps the size of the content.
@MainActor func showMacToolbar(
  _ win: NSWindow, _ toolbar: NSToolbar, _ shown: Bool,
  _ updateMinimum: (inout NSRect) -> Void = { _ in }
) {
  let attached = win.toolbar === toolbar
  guard attached != shown else { return }
  if !shown, win.reservesWindowButtons { return }
  // AppKit sizes the window in points even when its content has zoomed bounds.
  let prevSize = win.contentView?.frame.size ?? .zero
  if shown, win is ExactWindow,
    let options = Bundle.main.object(forInfoDictionaryKey: "ExactWindow") as? [String: Any],
    options["compactToolbar"] as? Bool == true
  {
    win.toolbarStyle = .unifiedCompact
  }
  var before = win.frame
  win.toolbar = shown ? toolbar : nil
  updateMinimum(&before)
  if prevSize.width > 0 && prevSize.height > 0 {
    win.setContentSize(prevSize)
    // The window was too tall until its content shrank back, and AppKit lifts it off the Dock.
    win.keepTop(of: before)
  }
}
