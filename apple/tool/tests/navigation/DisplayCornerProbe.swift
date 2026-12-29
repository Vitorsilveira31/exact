import UIKit

typealias SceneAckHandler = (CFRunLoopObserver, CFRunLoopActivity) -> Void
struct ExactScrollTerms {}
struct ExactScrollClearance {}
struct ExactSafeAreaInsets {
  var top, right, bottom, left: Float
}
class ScreenController: UIViewController {
  func fitViewport(_: SessionView, cover: Bool) {}
}
func exact_session_viewport_cover(_: UnsafeMutableRawPointer) -> Bool { true }
func exact_session_resize_with_insets(
  _: UnsafeMutableRawPointer, _: Float, _: Float, _: Float, _: ExactSafeAreaInsets
) -> Int32 { 0 }

@MainActor func exact_session_display_corner(_ session: UnsafeMutableRawPointer, _ radius: Float)
  -> Int32
{
  let page = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  guard page.radius != radius else { return 0 }
  page.radius = radius
  return 1
}

final class SessionView: UIView {
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var viewport = CGSize.zero, placedViewport = CGSize.zero, viewportInsets = UIEdgeInsets.zero
  var font: Float = 0
  var publishingLayout = false, applyingRevision = false, viewportUpdatePending = false
  struct Publication { var unapplied = false }
  let publication = Publication()
  var acknowledgement: CFRunLoopObserver?
  var acknowledgeViewport: SceneAckHandler?
  var contentRect: CGRect { bounds }
  var radius: Float?
  var frames: [Float] = []
  func take() { frames.append(radius!) }
  func sessionError() -> String { "viewport failed" }
  func refuse(_ reason: String) { fatalError(reason) }
}

@main @MainActor struct Probe {
  static func main() {
    guard #available(iOS 26, *) else { return }
    let rect = CGRect(x: 0, y: 0, width: 320, height: 480)
    let window = UIWindow(frame: rect)
    window.cornerConfiguration = .corners(
      topLeftRadius: 5, topRightRadius: 7, bottomLeftRadius: 19, bottomRightRadius: 9)
    let page = SessionView(frame: rect)
    window.addSubview(page)
    precondition(page.prepareOpeningViewport() == nil)
    precondition(page.radius == 19, "opening radius \(String(describing: page.radius))")
    precondition(!page.viewportUpdatePending)
    let sibling = SessionView(frame: rect)
    window.addSubview(sibling)
    precondition(sibling.prepareOpeningViewport() == nil)
    let probes = window.subviews.filter { !($0 is SessionView) }
    precondition(probes.count == 1)
    window.cornerConfiguration = .corners(radius: 27)
    window.layoutIfNeeded()
    for reader in [page, sibling] {
      reader.publishPendingViewport()
      precondition(reader.frames == [27], "changed radius \(reader.frames)")
    }
    let next = UIWindow(frame: rect)
    next.cornerConfiguration = .corners(radius: 12)
    next.addSubview(page)
    page.publishPendingViewport()
    precondition(page.frames == [27, 12], "move \(page.frames)")
    precondition(probes[0].superview === window)
    disposeDisplayCorner(page)
    precondition(next.subviews.count == 1, "disposed reader kept its probe")
    sibling.removeFromSuperview()
    precondition(probes[0].superview == nil, "last reader left")
  }
}
