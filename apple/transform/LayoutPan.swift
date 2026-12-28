import UIKit

@MainActor
final class LayoutPan: PanSelection {
  enum Sample {
    case move(CGPoint)
    case release(CGPoint)
    case cancel
  }

  private var deliver: ((Sample) -> Void)?
  private var scrollOnly = false
  private var previous: CGPoint?
  private var contact: CGPoint?
  private weak var touchedView: UIView?

  init(deliver: @escaping (Sample) -> Void) {
    self.deliver = deliver
    super.init(target: nil, action: nil)
    maximumNumberOfTouches = 1
    addTarget(self, action: #selector(changed))
  }

  func touchDown(_ point: CGPoint, on view: UIView?) {
    guard contact == nil else { return }
    contact = point
    touchedView = view
    captureSelection(at: view)
  }

  override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent) {
    if deliver != nil, contact == nil, let first = touches.first {
      let p = first.location(in: nil)
      if policy >> 8 != 0, let view {
        let box = view.convert(view.bounds, to: nil)
        let distance: CGFloat
        switch (policy >> 6) & 3 {
        case 0: distance = p.x - box.minX
        case 1: distance = box.maxX - p.x
        case 2: distance = p.y - box.minY
        default: distance = box.maxY - p.y
        }
        if p.x < box.minX || p.x > box.maxX || p.y < box.minY || p.y > box.maxY
          || distance > CGFloat(Float(bitPattern: (policy >> 8) << 7))
        {
          guard policy & 3 != 0 else {
            state = .failed
            return
          }
          scrollOnly = true
          cancelsTouchesInView = false
        }
      }
      touchDown(p, on: scrollOnly ? nil : first.view)
    }
    super.touchesBegan(touches, with: event)
  }

  override func reset() {
    super.reset()
    if scrollOnly { cancelsTouchesInView = true }
    scrollOnly = false
    clearContact()
  }

  private func clearContact() {
    captureSelection(at: nil)
    touchedView = nil
    contact = nil
    previous = nil
  }

  @discardableResult override func retire() -> (() -> Void)? {
    let callback = deliver
    let began = previous != nil
    deliver = nil
    clearContact()
    guard began, let callback, policy & 24 != 0 else { return nil }
    let sample: Sample = policy & 16 != 0 ? .cancel : .release(.zero)
    return { callback(sample) }
  }

  @objc func changed() {
    // Translation omits the distance travelled before UIKit recognized the pan.
    let point = contact == nil ? translation(in: nil) : location(in: nil)
    track(state, translation: point, velocity: velocity(in: nil))
  }

  // Window points stay stable when the handler moves the view under the finger.
  func track(_ phase: UIGestureRecognizer.State, translation point: CGPoint, velocity: CGPoint) {
    guard !scrollOnly else { return }
    if phase == .began { previous = contact ?? .zero }
    guard let last = previous else { return }
    let cancelled = phase == .cancelled || phase == .failed || selecting
    let finished = cancelled || phase == .ended
    previous = point
    if !cancelled && point != last {
      deliver?(.move(CGPoint(x: point.x - last.x, y: point.y - last.y)))
    }
    if finished { previous = nil }
    if cancelled && policy & 16 != 0 {
      deliver?(.cancel)
    } else if finished && policy & 8 != 0 {
      deliver?(.release(cancelled ? .zero : velocity))
    }
  }

  func travel(to point: CGPoint) -> CGPoint? {
    guard policy & 2 != 0, let contact else { return nil }
    return CGPoint(x: point.x - contact.x, y: point.y - contact.y)
  }

  override func accepts(_ direction: CGPoint) -> Bool {
    if scrollOnly { return super.accepts(scrollDirection(direction)) }
    if selecting { return false }
    if policy & 3 == 0 { return layoutPanCanBegin(direction, at: touchedView, within: view) }
    let delta = scrollDirection(direction)
    guard super.accepts(delta) else { return false }
    guard policy & 3 == 3, contact != nil else { return true }
    return layoutPanCanBegin(delta, at: touchedView, within: view, includingHandle: false)
  }

  func gestureRecognizer(
    _ gestureRecognizer: UIGestureRecognizer, shouldRequireFailureOf other: UIGestureRecognizer
  ) -> Bool {
    if other is UIScreenEdgePanGestureRecognizer { return true }
    guard let child = other as? LayoutPan, !child.scrollOnly,
      let parent = view, let descendant = child.view
    else { return false }
    return descendant !== parent && descendant.isDescendant(of: parent)
  }

  override func gestureRecognizer(
    _ gestureRecognizer: UIGestureRecognizer,
    shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer
  ) -> Bool {
    if let pan = other as? LayoutPan { return scrollOnly || pan.scrollOnly }
    return !canPrevent(other) && !(other is UIScreenEdgePanGestureRecognizer)
  }
}
