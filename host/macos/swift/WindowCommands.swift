// Wire kinds come from host_command_wire. A command addresses the session that
// issued it even if another window became key before the acknowledgement.
@MainActor func applyMacWindowCommand(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) {
  if kind == 99, closeEmbeddedRoute(host) { return }
  guard let window = host.window as? ExactWindow, window.sessionView === host else { return }
  switch kind {
  case 5:
    showMacWindow(window)
  case 6:
    if !hideMacWindowIfKept(window) {
      host.presentRefusal(
        macAccessory
          ? "hideWindow() requires a primary window with an enabled status item in accessory mode"
          : "hideWindow() requires a primary window with keepRunning or a status item")
    }
  case 7:
    let opacity = Float(bitPattern: arg)
    guard (0...1).contains(opacity) else {
      host.presentRefusal("setWindowOpacity() requires an opacity from 0 to 1")
      return
    }
    window.alphaValue = CGFloat(opacity)
  case 74, 75:
    applyMacPageZoom(host, kind, arg)
  case 8:
    guard window.styleMask.contains(.fullScreen) != (arg == 1) else { return }
    let fits =
      window.styleMask.contains(.resizable)
      && !window.collectionBehavior.contains(.fullScreenNone)
    if arg == 1, !fits || !window.isVisible || window.isMiniaturized {
      fputs("exact-macos: this window cannot enter full screen now\n", stderr)
      return
    }
    window.toggleFullScreen(nil)
  case 99:
    // The app ends with its last window, so the windows of the same action open first.
    drainAppWindowIntents(host)
    // performClose does nothing under a sheet, which a dialog and a modal page can be, so ask the
    // delegate as the close button does. An edited document alone needs AppKit's own review.
    if window.windowController != nil, window.attachedSheet == nil || window.isDocumentEdited {
      window.performClose(nil)
    } else if window.delegate?.windowShouldClose?(window) != false {
      window.close()
    }
  default:
    break
  }
}
