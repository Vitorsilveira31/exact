import AppKit

/// What `app-region` says of a box: whether its empty space moves the window (LLP 1252).
enum MacWindowRegion {
  case around, drag, noDrag
  /// The box needs a view that takes the presses on its empty space.
  var hits: Bool { self != .around }
}

func macWindowRegion(_ snapshot: Snapshot, _ id: UInt32) -> MacWindowRegion {
  let row: ExactSceneAuthored? = snapshot.row(id, .authored)
  let state = row?.state ?? 0
  return state & macRegionDrag != 0 ? .drag : state & macRegionNoDrag != 0 ? .noDrag : .around
}

@MainActor func applyMacWindowRegion(_ view: NSView, _ snapshot: Snapshot, _ id: UInt32) {
  (view as? SceneBoxView)?.windowRegion = macWindowRegion(snapshot, id)
}

func macKeepsTextPress(_ snapshot: Snapshot, _ id: UInt32) -> Bool {
  let row: ExactSceneText? = snapshot.row(id, .text)
  return (row?.selectable ?? 0) != 0
}

/// Whether a press on `hit` moves the window, or nil outside every region. The nearest region
/// decides, unless a control or `taker`, the view that listens for the press, is nearer.
@MainActor func macMovesWindow(_ hit: NSView?, unless taker: NSView? = nil) -> Bool? {
  guard let hit, hit.window is ExactWindow else { return nil }
  for view in sequence(first: hit, next: \.superview) {
    if view is NSControl || view is NSText { return false }
    let box = view as? SceneBoxView
    if let region = box?.windowRegion, region.hits { return region == .drag }
    if view === taker || box?.keepsPress == true { return false }
  }
  return nil
}

extension ExactWindow {
  // AppKit offers a press to each view under the pointer first, so a control, selectable text or
  // a scroll bar has taken its own.
  override func mouseDown(with event: NSEvent) {
    guard macMovesWindow(sessionView?.contentHit(at: event.locationInWindow)) == true else {
      return super.mouseDown(with: event)
    }
    performDrag(with: event)
  }
}
