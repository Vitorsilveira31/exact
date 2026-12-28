import UIKit

final class InkSurface: UIView {
  private(set) var sheet: InkSheet?

  func show(_ prompt: String) {
    guard sheet?.prompt != prompt else { return }
    retire()
    let next = InkSheet(frame: bounds)
    next.prompt = prompt
    next.autoresizingMask = [.flexibleWidth, .flexibleHeight]
    next.backgroundColor = .secondarySystemBackground
    next.isAccessibilityElement = true
    next.accessibilityLabel = "Draw " + prompt
    if #available(iOS 17, *) {
      next.accessibilityTraits.insert(.allowsDirectInteraction)
      next.accessibilityDirectTouchOptions = [.requiresActivation]
    }
    let pan = UIPanGestureRecognizer(target: next, action: #selector(InkSheet.drawStroke))
    pan.delegate = next
    next.addGestureRecognizer(pan)
    addSubview(next)
    sheet = next
  }

  func retire() {
    sheet?.isUserInteractionEnabled = false
    sheet?.accessibilityTraits.remove(.allowsDirectInteraction)
    sheet?.isAccessibilityElement = false
    sheet?.removeFromSuperview()
    sheet = nil
  }
}

final class InkSheet: UIView, UIGestureRecognizerDelegate {
  var prompt = ""
  private(set) var strokes: [UIBezierPath] = []

  // The enclosing Contract pan measures practice distance in window points.
  func gestureRecognizer(
    _ gestureRecognizer: UIGestureRecognizer,
    shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer
  ) -> Bool {
    other.view === superview || (other.view.map { isDescendant(of: $0) } ?? false)
  }

  @objc func drawStroke(_ pan: UIPanGestureRecognizer) {
    let point = pan.location(in: self)
    switch pan.state {
    case .began:
      let path = UIBezierPath()
      let delta = pan.translation(in: self)
      path.move(to: CGPoint(x: point.x - delta.x, y: point.y - delta.y))
      strokes.append(path)
    case .changed, .ended: break
    case .cancelled: return undoStroke()
    default: return
    }
    strokes.last?.addLine(to: point)
    setNeedsDisplay()
  }

  func undoStroke() {
    _ = strokes.popLast()
    setNeedsDisplay()
  }

  func clear() {
    strokes.removeAll()
    setNeedsDisplay()
  }

  override func draw(_ rect: CGRect) {
    UIColor.label.setStroke()
    for path in strokes { path.stroke() }
  }
}
