import AppKit
import TipKit

final class TipSlot: NSView {
  var measured: ((CGSize) -> Void)?
  private var tip: TipNSView?
  private var width: NSLayoutConstraint?

  func show(_ lesson: Lesson, browse: @escaping @MainActor @Sendable () -> Void) {
    guard tip == nil else { return }
    let child = TipNSView(lesson) { action in
      if action.id == "browse" { browse() }
    }
    tip = child
    child.translatesAutoresizingMaskIntoConstraints = false
    addSubview(child)
    let width = child.widthAnchor.constraint(equalToConstant: bounds.width)
    self.width = width
    NSLayoutConstraint.activate([
      width,
      child.leadingAnchor.constraint(equalTo: leadingAnchor),
      child.topAnchor.constraint(equalTo: topAnchor),
    ])
    needsLayout = true
  }

  override func layout() {
    if width?.constant != bounds.width { width?.constant = bounds.width }
    super.layout()
    guard let tip, bounds.width > 0 else { return }
    measured?(CGSize(width: bounds.width, height: ceil(tip.fittingSize.height)))
  }

  func clear() {
    tip?.removeFromSuperview()
    width = nil
    tip = nil
    measured?(.zero)
  }
}
