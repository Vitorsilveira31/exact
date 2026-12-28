import UIKit

/// Layout returned the row to its content. Core knows whether it had rested open.
@MainActor func reportSwipePlacement(
  _ scroll: UIScrollView, _ id: UInt32, _ generation: UInt32, _ closed: CGFloat
) {
  DispatchQueue.main.async { [weak scroll] in
    guard let scroll, let host = scroll.delegate as? SessionView,
      host.views[id] === scroll, let scene = host.snapshot,
      scene.node(id)?.generation == generation,
      scroll.contentOffset.x == closed, let target = scene.nativeTarget(id)
    else { return }
    host.nativeInput(target, .toggle, value: "open,closed")
  }
}
