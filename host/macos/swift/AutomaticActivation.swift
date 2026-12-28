extension ExactMacAppDelegate {
  @MainActor func watchMacActivation() {
    for name in [
      NSWindow.didBecomeMainNotification, NSWindow.didMiniaturizeNotification,
      NSWindow.didDeminiaturizeNotification, NSWindow.didChangeOcclusionStateNotification,
      NSWindow.willCloseNotification,
    ] {
      NotificationCenter.default.addObserver(
        self, selector: #selector(activationWindowChanged), name: name, object: nil)
    }
  }

  @MainActor @objc private func activationWindowChanged(_ note: Notification) {
    guard let window = note.object as? NSWindow, ordinaryWindow(window) else { return }
    // willClose precedes ordering out and selecting the next tab.
    if note.name == NSWindow.willCloseNotification {
      DispatchQueue.main.async { [weak self] in self?.updateMacActivation() }
    } else {
      updateMacActivation()
    }
  }

  @MainActor private func ordinaryWindow(_ window: NSWindow) -> Bool {
    guard !(window is NSPanel), !window.isSheet else { return false }
    return window is ExactWindow || window.windowController?.document is NSDocument
  }

  @MainActor func updateMacActivation() {
    guard macAutomatic, !ExactWindow.headless else { return }
    let open = NSApp.windows.contains { window in
      guard ordinaryWindow(window), window !== keptWindow.window else { return false }
      if let exact = window as? ExactWindow, exact.sessionView?.retired != false { return false }
      return window.isVisible || window.isMiniaturized || window.tabbedWindows?.count ?? 0 > 1
    }
    let policy: NSApplication.ActivationPolicy = open ? .regular : .accessory
    if NSApp.activationPolicy() != policy, !NSApp.setActivationPolicy(policy) {
      fputs("exact-macos: AppKit refused to change the activation policy\n", stderr)
    }
  }
}
