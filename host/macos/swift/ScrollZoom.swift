import AppKit

final class PhotoClick: NSClickGestureRecognizer, NSGestureRecognizerDelegate {
  weak var child: NSView?
  var generation: UInt32 = 0
  var source: String?
  var focus: CGPoint?
  var layout = CGRect.zero
  var extent = CGSize.zero
  let pan = NSPanGestureRecognizer()

  deinit { NotificationCenter.default.removeObserver(self) }

  @objc func movePhoto() {
    guard let scroll = view as? NSScrollView else { return }
    let clip = scroll.contentView
    let delta = pan.translation(in: clip)
    let moved = clip.bounds.offsetBy(dx: -delta.x, dy: -delta.y)
    clip.scroll(to: clip.constrainBoundsRect(moved).origin)
    scroll.reflectScrolledClipView(clip)
    pan.setTranslation(.zero, in: clip)
  }

  func gestureRecognizer(
    _ gesture: NSGestureRecognizer, shouldAttemptToRecognizeWith event: NSEvent
  )
    -> Bool
  {
    guard let scroll = view as? NSScrollView else { return false }
    var hit = scroll.contentView.hitTest(scroll.convert(event.locationInWindow, from: nil))
    while let item = hit, item !== scroll {
      if (item as? SceneBoxView)?.isPressable == true { return false }
      if item is NSControl || item is NSTextView || item is NSScrollView { return false }
      hit = item.superview
    }
    return true
  }

  @objc func clicked() {
    guard let scroll = view as? NSScrollView else { return }
    toggle(
      at: location(in: scroll.contentView),
      animate: !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion)
  }

  func toggle(at point: CGPoint, animate: Bool) {
    guard let scroll = view as? NSScrollView, isEnabled else { return }
    let scale = scroll.magnification > 1 ? 1 : min(2, scroll.maxMagnification)
    (animate ? scroll.animator() : scroll).setMagnification(scale, centeredAt: point)
  }

  @objc func alignPhoto() {
    guard let scroll = view as? NSScrollView, let child, let doc = scroll.documentView else {
      return
    }
    if pan.isEnabled != (scroll.magnification > 1) { pan.isEnabled = scroll.magnification > 1 }
    let port = scroll.contentView.bounds.size
    let size = child.frame.size
    // AppKit measures its clip in document points, so the visible port shrinks as we zoom.
    func axis(
      _ port: CGFloat, _ whole: CGFloat, _ length: CGFloat, _ start: CGFloat,
      _ content: CGFloat
    ) -> (CGFloat, CGFloat) {
      if length <= port { return ((port - length) / 2, port) }
      if length <= whole { return (0, length) }
      return (start, max(length, content))
    }
    let whole = scroll.contentView.frame.size
    let (x, w) = axis(port.width, whole.width, size.width, layout.minX, extent.width)
    let (y, h) = axis(port.height, whole.height, size.height, layout.minY, extent.height)
    let document = CGSize(width: w, height: h)
    if doc.frame.size != document { doc.setFrameSize(document) }
    let origin = CGPoint(x: x, y: y)
    if child.frame.origin != origin { child.setFrameOrigin(origin) }
  }
}

@MainActor func retirePhotoZoom(_ view: NSView) {
  if let scroll = view as? SceneScrollView { resetPhotoZoom(scroll) }
}

@MainActor func resetPhotoZoom(_ scroll: SceneScrollView) {
  guard let tap = scroll.photoClick else { return }
  NotificationCenter.default.removeObserver(tap)
  scroll.removeGestureRecognizer(tap.pan)
  scroll.removeGestureRecognizer(tap)
  scroll.magnification = 1
  scroll.maxMagnification = 1
  scroll.allowsMagnification = false
}

@MainActor func setPhotoZoom(
  _ scroll: SceneScrollView, _ child: NSView, limit: CGFloat, source: String?, generation: UInt32,
  taps: Bool, layout: CGRect = .zero, extent: CGSize = .zero
) {
  let tap = scroll.photoClick ?? PhotoClick()
  if tap.view == nil {
    tap.target = tap
    tap.action = #selector(PhotoClick.clicked)
    tap.delegate = tap
    tap.numberOfClicksRequired = 2
    scroll.addGestureRecognizer(tap)
    tap.pan.target = tap
    tap.pan.action = #selector(PhotoClick.movePhoto)
    tap.pan.delegate = tap
    scroll.addGestureRecognizer(tap.pan)
    scroll.minMagnification = 1
    NotificationCenter.default.addObserver(
      tap, selector: #selector(PhotoClick.alignPhoto),
      name: NSView.boundsDidChangeNotification, object: scroll.contentView)
  }
  if child !== tap.child || generation != tap.generation || source != tap.source {
    scroll.magnification = 1
    scroll.contentView.scroll(to: .zero)
    tap.focus = nil
    tap.child = child
    tap.source = source
    tap.generation = generation
  }
  tap.layout = layout
  tap.extent = extent
  if scroll.maxMagnification != limit { scroll.maxMagnification = limit }
  if scroll.magnification > limit { scroll.magnification = limit }
  scroll.allowsMagnification = limit > 1
  tap.isEnabled = taps && limit > 1
  tap.alignPhoto()
  if let focus = tap.focus {
    tap.focus = nil
    let clip = scroll.contentView
    let size = zoomSize(child)
    var rect = clip.bounds
    rect.origin = CGPoint(
      x: child.frame.midX + size.width * focus.x - rect.width / 2,
      y: child.frame.midY + size.height * focus.y - rect.height / 2)
    clip.scroll(to: clip.constrainBoundsRect(rect).origin)
    scroll.reflectScrolledClipView(clip)
  }
}

@MainActor private func zoomSize(_ child: some NSView) -> CGSize { child.bounds.size }
