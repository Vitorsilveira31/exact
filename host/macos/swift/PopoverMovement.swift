/// The place of the box `id`, with the part of it that shows.
private func macBox(
  _ host: SessionView, _ id: UInt32, _ snapshot: Snapshot
) -> MacPopoverHost.Anchor? {
  let view: NSView
  let rect: NSRect
  if let own = macStatusButton(host, id) ?? host.views[id] {
    (view, rect) = (own, own.bounds)
  } else {
    guard snapshot.node(id) != nil else { return nil }
    // A box that only lays out its children has no view of its own.
    let place = host.placement(id, in: snapshot)
    (view, rect) = (place.parent, place.frame)
  }
  guard view.window != nil, !view.isHiddenOrHasHiddenAncestor else { return nil }
  let shown = rect.intersection(view.visibleRect)
  return shown.isEmpty ? nil : (view, shown)
}

func macPopoverMovement(
  _ host: SessionView, _ snapshot: Snapshot, _ id: UInt32, _ invoker: UInt32,
  _ anchor: MacPopoverHost.Anchor, _ overlay: NSView?, _ panel: NSPopover?
) -> ((Snapshot) -> Void)? {
  weak var view = anchor.view
  var rect = anchor.rect
  var edge = macPopoverEdge(snapshot, id, invoker, anchor.view)
  return { [weak host, weak overlay, weak panel] next in
    guard let host, let box = macBox(host, invoker, next) else { return }
    let preferred = macPopoverEdge(next, id, invoker, box.view)
    guard overlay != nil || (box.view, box.rect, preferred) != (view, rect, edge) else { return }
    (view, rect, edge) = (box.view, box.rect, preferred)
    moveMacPopover(next, id, invoker, box, preferred, overlay, panel)
  }
}

func moveMacPopover(
  _ snapshot: Snapshot, _ id: UInt32, _ invoker: UInt32, _ anchor: MacPopoverHost.Anchor,
  _ edge: NSRectEdge?, _ overlay: NSView?, _ panel: NSPopover?
) {
  let (view, rect) = anchor
  if let overlay, let surface = overlay.superview {
    let size = overlay.frame.size
    let point = macPopoverOrigin(
      snapshot, id, invoker, surface, rect: view.convert(rect, to: surface), size.width,
      size.height)
    overlay.setFrameOrigin(
      NSPoint(
        x: floor(max(8, min(surface.bounds.width - size.width - 8, point.x))),
        y: floor(max(8, min(surface.bounds.height - size.height - 8, point.y)))))
  } else if let panel, panel.isShown {
    panel.show(relativeTo: rect, of: view, preferredEdge: edge ?? .maxY)
  }
}
