import UIKit

// Use the accessibility settings for spoken photos and immediate magnification.
enum UIAccessibility {
  static let isVoiceOverRunning = true
  static let isReduceMotionEnabled = true
}

typealias ZoomScrollBase = UIScrollView
final class SessionView: UIView, UIScrollViewDelegate {
  var views = [UInt32: UIView]()
  func placement(_ key: UInt32) -> (UIView, CGRect)? { (self, views[key]!.bounds) }
}
struct Revision { let raw: Int = 0 }
struct ZoomRow { let node: UInt32 }
final class Snapshot {
  var raw: Float = 3
  var size = CGSize(width: 300, height: 200)
  struct Node { let generation: UInt32 = 1 }
  func node(_ id: UInt32) -> Node? { Node() }
  func parent(_ id: UInt32) -> Int { id == 2 ? 1 : -1 }
  func children(_ id: UInt32) -> [UInt32] { [2] }
  func scrollExtent(_ id: UInt32) -> CGSize { size }
}
func exact_snapshot_scroll_zoom(_ limit: Float, _ id: UInt32) -> Float { id == 1 ? limit : 0 }
func exact_revision_scroll_zooms(_: Int, _: inout Int) -> UnsafePointer<ZoomRow>? { nil }

// A picture with extended edges keeps the pixels on a backdrop.
final class BackdropPhoto: UIImageView {
  let backdrop = UIImageView()
}
@MainActor func resolvedSceneImage(_ view: UIImageView) -> UIImage? {
  (view as? BackdropPhoto)?.backdrop.image ?? view.image
}

MainActor.assumeIsolated {
  let host = SessionView()
  let scene = Snapshot()
  let scroll = ZoomScroll(frame: CGRect(origin: .zero, size: scene.size))
  let photo = BackdropPhoto(frame: scroll.bounds)
  photo.contentMode = .scaleAspectFit
  photo.backdrop.image = UIGraphicsImageRenderer(size: CGSize(width: 200, height: 200)).image { _ in
  }
  photo.isAccessibilityElement = true
  photo.accessibilityLabel = "Label"
  host.addSubview(scroll)
  scroll.addSubview(photo)
  host.views = [1: scroll, 2: photo]
  applyScrollZoom(host, Revision(), scene, [1])
  precondition(scroll.isAccessibilityElement && scroll.accessibilityTraits.contains(.supportsZoom))
  scroll.accessibilityLabel = ""
  precondition(scroll.accessibilityLabel == "Label")
  scroll.accessibilityLabel = "Photo"
  precondition(scroll.accessibilityLabel == "Photo")
  final class ControlTouch: UITouch {
    let button = UIButton()
    override var view: UIView? { button }
  }
  let tap = scroll.gestureRecognizers!.compactMap { $0 as? PhotoTap }.first!
  precondition(!tap.gestureRecognizer(tap, shouldReceive: ControlTouch()))
  let point = CGPoint(x: 80, y: 40)
  precondition(scroll.accessibilityZoomIn(at: point))
  precondition(scroll.zoomScale == 2 && scroll.contentOffset == point)
  if !zoomOwnsExtent(scroll) { scroll.contentSize = scene.size }
  settleLinkedHosts(host, Revision(), scene, [], [1])
  precondition(scroll.contentOffset == point)
  let before = scroll.bounds.midX - photo.center.x
  for mode in [UIView.ContentMode.scaleAspectFit, .center] {
    photo.contentMode = mode
    rememberPhotoZoom(host, [2])
    scene.size.width -= 40
    scroll.bounds.size = scene.size
    photo.bounds.size = scene.size
    photo.center = CGPoint(x: scene.size.width / 2, y: scene.size.height / 2)
    scroll.contentSize = scene.size
    scroll.contentOffset = .zero
    settleLinkedHosts(host, Revision(), scene, [], [2])
    precondition(scroll.contentSize.width == 2 * scene.size.width)
    precondition(scroll.bounds.midX - photo.center.x == before && tap.focus == nil)
  }
  precondition(scroll.accessibilityZoomIn(at: point) && scroll.zoomScale == 3)
  precondition(!scroll.accessibilityZoomIn(at: point))
  precondition(scroll.accessibilityZoomOut(at: point) && scroll.zoomScale == 1.5)
  precondition(scroll.accessibilityZoomOut(at: point) && scroll.zoomScale == 1)
  precondition(!scroll.accessibilityZoomOut(at: point))
  photo.frame = CGRect(x: 0, y: 0, width: 120, height: 80)
  applyScrollZoom(host, Revision(), scene, [2])
  precondition(scroll.accessibilityZoomIn(at: point))
  rememberPhotoZoom(host, [1])
  scene.raw = 0
  applyScrollZoom(host, Revision(), scene, [1])
  precondition(scroll.zoomScale == 1 && scroll.maximumZoomScale == 1 && photo.transform.isIdentity)
  precondition(!scroll.accessibilityTraits.contains(.supportsZoom))
  precondition(host.viewForZooming(in: scroll) == nil && tap.view == nil)
  precondition(photo.frame.origin == .zero && scroll.contentSize == scene.size)
  precondition(scroll.delegate == nil && !zoomOwnsExtent(scroll))

  scene.raw = 3
  applyScrollZoom(host, Revision(), scene, [1])
  scroll.zoomScale = 2
  retireLinkedView(host, 1, scroll, departing: false, held: false)
  precondition(scroll.zoomScale == 1 && scroll.photo == nil && scroll.delegate == nil)

  scroll.delegate = host
  applyScrollZoom(host, Revision(), scene, [1])
  resetLinkedView(host, 1, scroll)
  precondition(scroll.delegate === host && scroll.photo == nil)
}
