import UIKit

extension FoldHostProbeMain {
  static func verifyStatusBar(_ host: SessionView) {
    if host.traitCollection.userInterfaceIdiom == .phone {
      let page = UIViewController()
      let wrapper = UIView(frame: host.bounds)
      let named = UIScrollView(frame: host.bounds)
      let other = UIScrollView(frame: host.bounds)
      page.view.addSubview(other)
      page.view.addSubview(wrapper)
      wrapper.addSubview(named)
      page.setContentScrollView(named, for: .top)
      registerStatusBarPort(host, named)
      registerStatusBarPort(host, other)
      syncStatusBarPorts(host, true)
      check(other.scrollsToTop && !named.scrollsToTop, "fitting ports lost page order")
      other.contentSize.height = other.bounds.height + 10
      syncStatusBarPorts(host, true)
      check(other.scrollsToTop && !named.scrollsToTop, "fitting reader took the tap")
      named.contentSize.height = named.bounds.height + 10
      syncStatusBarPorts(host, true)
      check(named.scrollsToTop && !other.scrollsToTop, "missing named reader")
      wrapper.alpha = 0
      syncStatusBarPorts(host, true)
      check(other.scrollsToTop && !named.scrollsToTop, "invisible ancestor took the tap")
      disposeStatusBarPorts(host)
      check(StatusBarPorts.attached(host) == nil, "retained status bar ports")
    }
  }

  static func verifyPhases(_ host: SessionView, _ parent: UIView, _ frame: CGRect) {
    final class MovingDocument: CompletionScroll {
      var simulatesDrag = false
      var simulatesCoast = false
      var animating = false
      override var animatingOffset: Bool { animating }
      override var isDragging: Bool { simulatesDrag }
      override var isDecelerating: Bool { simulatesCoast }
      var fingerDown = false
      override var isTracking: Bool { fingerDown }
    }
    let port = MovingDocument(frame: frame)
    port.contentInsetAdjustmentBehavior = .never
    port.tag = 94
    host.views[94] = port
    parent.addSubview(port)
    defer { port.removeFromSuperview() }
    probe_scroll_fields(128)
    sampleScrollGeometry(host)
    guard let observer = port.gestureRecognizers?.first(where: { $0 is TrackingTouch }) else {
      return check(false, "missing tracking observer")
    }
    let start = port.contentOffset
    port.fingerDown = true
    observer.touchesBegan([], with: UIEvent())
    drainOwnerReports()
    check(probe_scroll().phase == 1, "a resting touch did not report tracking")
    port.contentSize.height += 80
    port.fingerDown = false
    observer.touchesCancelled([], with: UIEvent())
    drainOwnerReports()
    check(probe_scroll().phase == 0 && port.contentOffset == start, "cancel did not restore idle")
    port.simulatesDrag = true
    phaseChanged(port)
    drainOwnerReports()
    check(probe_scroll().phase == 2, "missing drag")
    port.simulatesCoast = true
    phaseChanged(port)
    drainOwnerReports()
    check(probe_scroll().phase == 3, "missing coast")
    port.simulatesCoast = false
    port.simulatesDrag = false
    port.contentSize.height = port.bounds.height + 500
    check(host.retargetEnd(port, CGPoint(x: 0, y: port.end)), "end reveal did not start")
    drainOwnerReports()
    check(probe_scroll().phase == 4, "end reveal did not report animating")
    port.cancelEndReveal()
    drainOwnerReports()
    check(probe_scroll().phase == 0, "cancelled reveal did not settle")
    port.animating = true
    phaseChanged(port)
    drainOwnerReports()
    check(probe_scroll().phase == 4, "missing native animation")
    phaseSettled(port)
    port.animating = false
    drainOwnerReports()
    check(probe_scroll().phase == 0, "completion sampled UIKit too early")
    probe_scroll_fields(0)
    host.snapshot?.header.revision += 1
    sampleScrollGeometry(host)
    check(observer.view == nil, "unused observer stayed attached")
  }
}
