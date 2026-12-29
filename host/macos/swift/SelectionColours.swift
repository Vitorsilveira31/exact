import AppKit

private func isMacSelection(_ light: UInt32, _ dark: UInt32) -> Bool {
  dark == 0 && (light == macSelectedItem || light == macSelectedItemText)
}

@MainActor func macSelectionColour(_ view: NSView, _ light: UInt32, _ dark: UInt32) -> CGColor? {
  guard isMacSelection(light, dark) else { return nil }
  let active =
    (view.window as? ExactWindow)?.sessionView?.isWindowKey ?? view.window?.isKeyWindow ?? false
  let colour: NSColor
  if light == macSelectedItem {
    colour = active ? .selectedContentBackgroundColor : .unemphasizedSelectedContentBackgroundColor
  } else {
    colour = active ? .alternateSelectedControlTextColor : .unemphasizedSelectedTextColor
  }
  var resolved: CGColor?
  macViewAppearance(view).performAsCurrentDrawingAppearance { resolved = colour.cgColor }
  return resolved
}

@MainActor func macButtonInk(_ face: MacButtonFace, _ ink: ExactSceneTextColour) -> NSColor {
  guard isMacSelection(ink.light, ink.dark) else { return macCaptionColor(ink.light, ink.dark) }
  return NSColor(name: nil) { [weak face] _ in
    MainActor.assumeIsolated {
      guard let face, let colour = macSelectionColour(face, ink.light, ink.dark) else {
        return .labelColor
      }
      return NSColor(cgColor: colour) ?? .labelColor
    }
  }
}

extension SessionView {
  // Sheets and popovers have their own windows outside ExactWindow's key callbacks.
  func observeSelectionWindows() {
    for name in [NSWindow.didBecomeKeyNotification, NSWindow.didResignKeyNotification] {
      NotificationCenter.default.addObserver(
        self, selector: #selector(selectionKeyChanged), name: name, object: nil)
    }
  }

  @objc private func selectionKeyChanged(_ note: Notification) {
    guard let window = note.object as? NSWindow, !(window is ExactWindow) else { return }
    refreshSelectionColours(self, in: window)
  }
}

// A key change leaves the scene and the appearance unchanged. Both layer caches
// need invalidation even when the app has no page focus subscription.
@MainActor func refreshSelectionColours(_ host: SessionView) {
  refreshSelectionColours(host, in: host.window)
}

@MainActor private func refreshSelectionColours(_ host: SessionView, in window: NSWindow?) {
  guard let scene = host.snapshot else { return }
  for (id, view) in host.views where view.window === window {
    if isMacVectorView(view) { view.needsDisplay = true }
    if let face = (view as? SceneControlView)?.face,
      face.titleInk.map({ isMacSelection($0.light, $0.dark) }) == true
        || face.faceSpec.imagePlacement >= 3
    {
      face.invalidateDisplay()
    }
    let surface = (view as? SceneLinkTextView)?.textView ?? view
    if let paint: ExactScenePaint = scene.row(id, .paint),
      isMacSelection(paint.background_light, paint.background_dark)
    {
      (surface as? SceneBoxView)?.invalidateLayer()
      surface.needsDisplay = true
    }
    if let ink: ExactSceneTextColour = scene.row(id, .textcolour),
      isMacSelection(ink.light, ink.dark)
    {
      (surface as? SceneBitmapView)?.invalidateDisplay()
    }
  }
}
