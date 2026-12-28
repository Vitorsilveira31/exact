import UIKit

struct ScrollDrag {
  let node: UInt32, generation: UInt32
  var moved = false
  var velocity = CGPoint.zero
  var destination: CGPoint?
}

class DragScroll: DragScrollBase {
  var drag: ScrollDrag?
}

@MainActor func setScrollDrag(_ view: UIView, _ id: UInt32, _ generation: UInt32?) {
  (view as? DragScroll)?.drag = generation.map { ScrollDrag(node: id, generation: $0) }
}

@MainActor func tracksScrollDrag(_ scroll: UIScrollView) -> Bool {
  (scroll as? DragScroll)?.drag != nil
}

@MainActor func markScrollDragMoved(_ scroll: UIScrollView) {
  (scroll as? DragScroll)?.drag?.moved = true
}

// The snap delegate can change the proposed destination before UIKit takes it.
@MainActor func projectScrollDrag(
  _ host: SessionView, _ scroll: UIScrollView, _ velocity: CGPoint, _ destination: CGPoint
) {
  guard let view = scroll as? DragScroll else { return }
  view.drag?.velocity = velocity
  view.drag?.destination = destination
}

@MainActor func scrollDragEndHook(
  _ host: SessionView, _ scroll: UIScrollView, _ id: UInt32, _ cancelled: Bool, _ decelerate: Bool
) {
  guard let view = scroll as? DragScroll, let drag = view.drag else { return }
  view.drag = nil
  guard id == drag.node, let target = host.snapshot?.nativeTarget(id),
    target.target.generation == drag.generation
  else { return }
  let current = mainAxis(scroll).origins.position
  let stop =
    !cancelled && decelerate ? mainAxis(scroll, at: drag.destination).origins.position : current
  // A bounce at an edge with no movement in range has no scrollend.
  let settling = !cancelled && decelerate && (stop != current || drag.moved)
  let v = cancelled ? .zero : drag.velocity
  host.nativeInput(
    target, .scrolldragend, value: "\(v.x),\(v.y),\(stop.x),\(stop.y),\(settling ? 1 : 0)")
}
