import AppKit

private func zoomSource(_: some NSView) -> String? { nil }
private func zoomDoubleTap<T>(_: T, _: UInt32) -> Bool { true }

@MainActor func rememberPhotoZoom(_ host: SessionView, _ frames: [UInt32]) {
  for id in frames {
    guard let view = host.views[id],
      let scroll = (view as? SceneScrollView) ?? (view.enclosingScrollView as? SceneScrollView),
      scroll.magnification > 1,
      let tap = scroll.photoClick,
      let child = tap.child
    else { continue }
    let size = zoomSize(child)
    guard size.width > 0, size.height > 0 else { continue }
    let clip = scroll.contentView.bounds
    tap.focus = CGPoint(
      x: (clip.midX - child.frame.midX) / size.width,
      y: (clip.midY - child.frame.midY) / size.height)
  }
}

@MainActor func applyScrollZoom(
  _ host: SessionView, _ revision: Revision, _ scene: Snapshot, _ changed: Set<UInt32>,
  _ placed: [UInt32]
) {
  for id in zoomChanges(revision, scene, changed.union(placed)) {
    guard let scroll = host.views[id] as? SceneScrollView else { continue }
    let limit = zoomLimit(scene, id)
    if limit == 0 && scroll.photoClick == nil { continue }
    guard let key = scene.firstChild(id, only: true), let child = host.views[key],
      let node = scene.node(key)
    else {
      resetPhotoZoom(scroll)
      continue
    }
    if limit == 0 {
      resetPhotoZoom(scroll)
      child.setFrameOrigin(node.frame.origin)
      scroll.updateExtent(scene.scrollExtent(id))
      continue
    }
    setPhotoZoom(
      scroll, child, limit: limit, source: zoomSource(child), generation: node.generation,
      taps: zoomDoubleTap(scene, id), layout: node.frame, extent: scene.scrollExtent(id))
  }
}

extension SceneScrollView {
  var photoClick: PhotoClick? {
    gestureRecognizers.first { $0 is PhotoClick } as? PhotoClick
  }

  override func smartMagnify(with event: NSEvent) {
    guard let tap = photoClick else { return super.smartMagnify(with: event) }
    if tap.gestureRecognizer(tap, shouldAttemptToRecognizeWith: event) {
      tap.toggle(
        at: contentView.convert(event.locationInWindow, from: nil),
        animate: !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion)
    }
  }
}
