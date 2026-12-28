import AppKit

final class Scene {
  func node(_ id: UInt32) -> UInt32? { id }
  func inert(_ id: UInt32) -> Bool { false }
}
@MainActor final class SessionView {
  var snapshot: Scene? = Scene()
  var views = [UInt32: NSView]()
  var window: NSWindow?
}
@MainActor func macInputWindow(_ host: SessionView) -> NSWindow? { host.window }
extension NSClipView {
  var scrollRange: CGRect {
    CGRect(
      x: 0, y: 0, width: max(0, documentRect.width - bounds.width),
      height: max(0, documentRect.height - bounds.height))
  }
}
final class SceneScrollView: NSScrollView {
  var flashes = [CGFloat]()
  override func flashScrollers() {
    flashes.append(documentView!.bounds.height)
    super.flashScrollers()
  }
}
MainActor.assumeIsolated {
  _ = NSApplication.shared
  let host = SessionView()
  let frame = CGRect(x: 0, y: 0, width: 250, height: 160)
  let window = NSWindow(
    contentRect: frame, styleMask: [.borderless], backing: .buffered, defer: false)
  let scroll = SceneScrollView(frame: frame)
  window.contentView = scroll
  host.window = window
  host.views[1] = scroll
  scroll.hasVerticalScroller = true
  scroll.hasHorizontalScroller = false
  scroll.documentView = NSView(frame: CGRect(x: 0, y: 0, width: 140, height: 80))
  flashIndicators(host, 1)
  scroll.documentView!.setFrameSize(CGSize(width: 140, height: 400))
  scroll.layoutSubtreeIfNeeded()
  scroll.contentView.scroll(to: CGPoint(x: 0, y: 20))
  let start = scroll.contentView.bounds.origin
  flashIndicators(host, 1)
  precondition(scroll.contentView.bounds.origin == start)
  scroll.isHidden = true
  flashIndicators(host, 1)
  scroll.isHidden = false
  scroll.hasVerticalScroller = false
  flashIndicators(host, 1)
  scroll.hasVerticalScroller = true
  host.views[1] = nil
  flashIndicators(host, 1)
  precondition(scroll.flashes == [400])
}
