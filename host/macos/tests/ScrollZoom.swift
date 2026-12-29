import AppKit

func followMacReveal(
  _: SessionView, _: UInt32, _: UInt32, _: UInt32?, _: (MacRevealMeasure?) -> Void
) -> Bool { false }

struct ZoomRow { let node: UInt32 }
struct Revision { var raw: UnsafePointer<ZoomRow>? }
extension Snapshot {
  var raw: Float { zoom }
  func scrollExtent(_ id: UInt32) -> CGSize { frames[id]!.size }
  func firstChild(_ id: UInt32, only: Bool) -> UInt32? { children(id).first }
}
func exact_snapshot_scroll_zoom(_ limit: Float, _ id: UInt32) -> Float { id == 1 ? limit : 0 }
func exact_revision_scroll_zooms(_ row: UnsafePointer<ZoomRow>?, _ count: inout Int)
  -> UnsafePointer<ZoomRow>?
{
  count = row == nil ? 0 : 1
  return row
}

MainActor.assumeIsolated {
  _ = NSApplication.shared
  let frame = CGRect(x: 0, y: 0, width: 300, height: 200)
  let window = NSWindow(
    contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
  let host = SessionView(frame: frame)
  window.contentView = host
  let scroll = SceneScrollView(nodeId: 1, frame: frame)
  host.addSubview(scroll)
  let doc = scroll.flippedDoc
  doc.frame = frame
  let photo = NSView(frame: frame)
  doc.addSubview(photo)
  let clip = scroll.contentView
  let scene = host.snapshot!
  scene.frames = [1: frame, 2: frame]
  scene.childIds[1] = [2]
  scene.parents[2] = 1
  host.views = [1: scroll, 2: photo]
  let delta = Revision()
  withUnsafePointer(to: ZoomRow(node: 1)) { row in
    applyScrollZoom(host, Revision(raw: row), scene, [], [])
  }
  scroll.layoutSubtreeIfNeeded()
  precondition(
    scroll.allowsMagnification && scroll.minMagnification == 1 && scroll.maxMagnification == 4)
  let corner = CGPoint(x: 30, y: 20)
  let tap = scroll.gestureRecognizers.compactMap { $0 as? PhotoClick }.first!
  let click = NSEvent.mouseEvent(
    with: .leftMouseDown, location: clip.convert(corner, to: nil), modifierFlags: [],
    timestamp: 0, windowNumber: window.windowNumber, context: nil, eventNumber: 1,
    clickCount: 2, pressure: 1)!
  let button = SceneBoxView(frame: photo.bounds)
  button.isPressable = true
  button.addSubview(NSView(frame: button.bounds))
  photo.addSubview(button)
  precondition(!tap.gestureRecognizer(tap, shouldAttemptToRecognizeWith: click))
  scroll.smartMagnify(with: click)
  precondition(scroll.magnification == 1)
  button.removeFromSuperview()
  scroll.smartMagnify(with: click)
  precondition(scroll.magnification == 2 && clip.bounds.origin == CGPoint(x: 15, y: 10))
  precondition(tap.pan.isEnabled)
  photo.addSubview(button)
  precondition(!tap.gestureRecognizer(tap.pan, shouldAttemptToRecognizeWith: click))
  button.removeFromSuperview()
  tap.pan.setTranslation(CGPoint(x: -20, y: -15), in: clip)
  tap.movePhoto()
  precondition(clip.bounds.origin == CGPoint(x: 35, y: 25))
  tap.toggle(at: corner, animate: false)
  precondition(scroll.magnification == 1 && !tap.pan.isEnabled)
  scroll.setMagnification(2.2, centeredAt: corner)
  applyScrollZoom(host, delta, scene, [2], [])
  precondition(abs(photo.convert(photo.bounds, to: scroll).width - 660) < 0.01)
  setPhotoZoom(scroll, photo, limit: 1.5, source: nil, generation: 1, taps: false)
  precondition(scroll.magnification == 1.5 && !tap.isEnabled)
  tap.toggle(at: corner, animate: false)
  precondition(scroll.magnification == 1.5)
  setPhotoZoom(scroll, photo, limit: 4, source: "b", generation: 1, taps: true)
  precondition(scroll.magnification == 1 && clip.bounds.origin == .zero && tap.isEnabled)
  photo.frame.size = CGSize(width: 120, height: 80)
  applyScrollZoom(host, delta, scene, [2], [])
  precondition(photo.frame.origin == CGPoint(x: 90, y: 60))
  scroll.magnification = 2
  precondition(photo.frame.origin == CGPoint(x: 15, y: 10))
  scroll.magnification = 4
  precondition(photo.frame.origin == .zero && doc.frame.size == photo.frame.size)
  let before = (clip.bounds.midX - photo.frame.midX) / photo.frame.width
  rememberPhotoZoom(host, [2])
  photo.frame = CGRect(x: 0, y: 0, width: 160, height: 80)
  applyScrollZoom(host, delta, scene, [], [2])
  precondition(abs((clip.bounds.midX - photo.frame.midX) / photo.frame.width - before) < 0.01)
  scene.frames[2] = photo.frame
  scroll.magnification = 2
  scene.zoom = 0
  applyScrollZoom(host, delta, scene, [1], [])
  precondition(scroll.magnification == 1 && !scroll.allowsMagnification && tap.view == nil)
  precondition(tap.pan.view == nil && photo.frame.origin == .zero && doc.frame == frame)
  scene.zoom = 4
  applyScrollZoom(host, delta, scene, [1], [])
  scroll.magnification = 2
  let retired = scroll.photoClick!
  retirePhotoZoom(scroll)
  scroll.removeFromSuperview()
  precondition(retired.view == nil && retired.pan.view == nil && scroll.magnification == 1)
  photo.frame.origin.x = 111
  NotificationCenter.default.post(name: NSView.boundsDidChangeNotification, object: clip)
  precondition(photo.frame.origin.x == 111)

  host.addSubview(scroll)
  applyScrollZoom(host, delta, scene, [1], [])
  scroll.magnification = 2
  scroll.resetForRecycle(oldId: 1, newId: 3, host: host)
  precondition(scroll.magnification == 1 && !scroll.allowsMagnification)
  precondition(!scroll.gestureRecognizers.contains { $0 is PhotoClick })
}
