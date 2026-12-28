import UIKit

// Observe the touch before the pan threshold. Never recognize, delay a
// control's action or compete with the pan of an enclosing pager.
private final class TrackingTouch: UIGestureRecognizer {
  override func canPrevent(_ other: UIGestureRecognizer) -> Bool { false }
  override func canBePrevented(by other: UIGestureRecognizer) -> Bool { false }

  override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent) {
    (view as? GeometryScroll)?.requestSample()
  }

  override func touchesEnded(_ touches: Set<UITouch>, with event: UIEvent) {
    (view as? GeometryScroll)?.requestSample()
    if numberOfTouches <= touches.count { state = .failed }
  }

  override func touchesCancelled(_ touches: Set<UITouch>, with event: UIEvent) {
    state = .failed
    (view as? GeometryScroll)?.requestSample()
  }
}

@MainActor private final class PhaseReaders {
  static let key = unsafeBitCast(PhaseReaders.self, to: UnsafeRawPointer.self)
  let ports = NSHashTable<GeometryScroll>.weakObjects()

  static func attached(_ host: SessionView) -> PhaseReaders? {
    objc_getAssociatedObject(host, key) as? PhaseReaders
  }
}

@MainActor private func pruneTracking(_ host: SessionView, _ revision: UInt64) {
  guard let readers = PhaseReaders.attached(host) else { return }
  for port in readers.ports.allObjects where port.readerRevision != revision {
    port.geometryFields = 0
    observeTracking(port)
  }
}

@MainActor private func observeTracking(_ port: GeometryScroll) {
  guard let host = port.geometryHost else { return }
  let current = port.gestureRecognizers?.first { $0 is TrackingTouch }
  if port.geometryFields & 128 == 0 {
    if let current {
      port.removeGestureRecognizer(current)
      PhaseReaders.attached(host)?.ports.remove(port)
    }
  } else if current == nil {
    let readers = PhaseReaders.attached(host) ?? PhaseReaders()
    readers.ports.add(port)
    objc_setAssociatedObject(host, PhaseReaders.key, readers, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    let touch = TrackingTouch(target: nil, action: nil)
    touch.cancelsTouchesInView = false
    touch.delaysTouchesEnded = false
    port.addGestureRecognizer(touch)
  }
}

@MainActor private func scrollPhase(_ port: GeometryScroll) -> UInt8 {
  // UIKit keeps isDragging true while a released pan coasts.
  if port.isDecelerating && !port.isTracking { return 3 }
  if port.isDragging { return 2 }
  if port.isTracking { return 1 }
  if endRevealActive(port) || (port as? CompletionScroll)?.animatingOffset == true { return 4 }
  return 0
}

@MainActor func revealPhaseChanged(_ scroll: UIScrollView) { phaseChanged(scroll) }

@MainActor func phaseChanged(_ scroll: UIScrollView) {
  guard let port = scroll as? GeometryScroll, port.geometryFields & 128 != 0,
    port.reported?.phase != scrollPhase(port)
  else { return }
  port.requestSample()
}

// UIKit can still report motion inside the completion callback.
@MainActor func phaseSettled(_ scroll: UIScrollView) {
  guard let port = scroll as? GeometryScroll, port.geometryFields & 128 != 0 else { return }
  port.requestSample()
}
