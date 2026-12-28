import UIKit

// Resolve the untransformed box once per layout. A keyframe can move the
// subject without moving the endpoints of its own timeline.
@MainActor struct ViewTimeline {
  let source: UInt32
  private let horizontal: Bool
  private let reversed: Bool
  private let start, length: CGFloat
  private let credit: UIEdgeInsets

  init?(_ consumer: UInt32, _ id: UInt32, _ session: SessionView, _ snapshot: Snapshot) {
    guard consumer == MotionWire.viewX || consumer == MotionWire.viewY,
      let box = snapshot.node(id)
    else { return nil }
    horizontal = consumer == MotionWire.viewX
    length = CGFloat(horizontal ? box.width : box.height)
    var origin = CGFloat(horizontal ? box.x : box.y)
    var parent = snapshot.parent(id)
    while let node = UInt32(exactly: parent) {
      if let scroll = session.views[node] as? UIScrollView, !(scroll is UITextView) {
        source = node
        start = origin - scrollBorder(scroll)
        reversed = horizontal && scrollsLeft(session, node)
        credit = reorderCredit(session, node)
        return
      }
      guard let ancestor = snapshot.node(node) else { return nil }
      origin += CGFloat(horizontal ? ancestor.x : ancestor.y)
      parent = snapshot.parent(node)
    }
    return nil
  }

  func travel(_ visible: CGRect, _ content: CGSize) -> (Double, Double) {
    let port = visible.inset(by: credit)
    let scrollable = horizontal ? content.width > visible.width : content.height > visible.height
    let size = horizontal ? port.width : port.height
    guard scrollable, size > 0 else { return (0, 0) }
    let distance = (horizontal ? port.maxX : port.maxY) - start
    let span = size + length
    return (Double(reversed ? span - distance : distance), Double(span))
  }
}

private func scrollBorder<T>(_: T?) -> CGFloat { 0 }
