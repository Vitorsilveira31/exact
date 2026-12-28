private final class MacDialogBackdrop: NSView {
  weak var dialogs: MacDialogHost?
  var row = ExactSceneDialog()
  let material = NSVisualEffectView()
  let tint = NSView()

  func install(in scrim: NSView) {
    material.material = .popover
    material.blendingMode = .withinWindow
    material.state = .active
    tint.wantsLayer = true
    for layer in [material, tint] {
      layer.frame = bounds
      layer.autoresizingMask = [.width, .height]
      addSubview(layer)
    }
    setAccessibilityElement(false)
    setAccessibilityChildren([])
    autoresizingMask = [.width, .height]
    scrim.addSubview(self, positioned: .below, relativeTo: scrim.subviews.first)
  }

  override func viewDidMoveToWindow() {
    super.viewDidMoveToWindow()
    let center = NSWorkspace.shared.notificationCenter
    let change = NSWorkspace.accessibilityDisplayOptionsDidChangeNotification
    center.removeObserver(self, name: change, object: nil)
    guard window != nil else { return }
    center.addObserver(self, selector: #selector(refresh), name: change, object: nil)
    refresh()
  }

  override func viewDidChangeEffectiveAppearance() {
    super.viewDidChangeEffectiveAppearance()
    refresh()
  }

  @objc func refresh() {
    material.isHidden =
      row.backdrop_flags & 2 == 0 || NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency
    tint.layer?.backgroundColor =
      row.backdrop_flags & 1 == 0
      ? NSColor(white: 0, alpha: 0.36).cgColor
      : packedCGColor(macViewIsDark(self) ? row.backdrop_dark : row.backdrop_light)
  }

  override func hitTest(_ point: NSPoint) -> NSView? { super.hitTest(point) == nil ? nil : self }

  override func mouseDown(with event: NSEvent) {
    if row.closedby == 2 { dialogs?.requestCloseDialog(row.node) }
  }
}

func updateMacDialogBackdrop(
  _ scrim: NSView, _ snapshot: Snapshot, _ id: UInt32, _ dialogs: MacDialogHost
) {
  let held = scrim.subviews.first as? MacDialogBackdrop
  guard let row: ExactSceneDialog = snapshot.row(id, .dialog), row.backdrop_flags != 0 else {
    if let held {
      held.removeFromSuperview()
      scrim.appearance = nil
      scrim.layer?.backgroundColor = NSColor(white: 0, alpha: 0.36).cgColor
    }
    return
  }
  let view = held ?? MacDialogBackdrop(frame: scrim.bounds)
  if held == nil {
    scrim.layer?.backgroundColor = nil
    view.install(in: scrim)
    view.dialogs = dialogs
  }
  view.row = row
  scrim.appearance = macDialogAppearance(snapshot, id)
  view.refresh()
}
