import UIKit

// An app can link both, and then a swipe row inherits from the scroller that reports drags.
typealias DragScrollBase = UIScrollView
typealias SwipeScrollBase = DragScroll
struct Input { let target = (generation: UInt32(1), id: UInt32(0)) }
enum InputKind { case scrolldragend }
@MainActor func mainAxis(_ scroll: UIScrollView, at point: CGPoint? = nil) -> (
  origins: (position: CGPoint, Void), Void
) { ((point ?? scroll.contentOffset, ()), ()) }
struct ExactSceneSite { let grouped_edges: UInt32 }
struct Node { let frame: CGRect, generation: UInt32 }
enum Table { case site }
final class Snapshot {
  struct Header { var revision: UInt64 = 1 }
  var header = Header()
  var disabled = false, empty = false
  func row(_ id: UInt32, _ table: Table) -> ExactSceneSite? {
    id == 5 ? ExactSceneSite(grouped_edges: 256 | (1 << 11) | 512) : nil
  }
  func node(_ id: UInt32) -> Node? {
    if empty && id != 5 { return Node(frame: .zero, generation: 1) }
    let (x, w) = [(0, 320), (0, 72), (72, 320), (392, 66), (458, 82), (0, 320)][Int(id)]
    return Node(frame: CGRect(x: 320 - x - w, y: 0, width: w, height: 44), generation: 1)
  }
  func children(_ id: UInt32) -> [UInt32] { [1, 2, 3, 4] }
  func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool { !disabled || id != 1 }
  func name(_ id: UInt32) -> String { ["", "Pin", "", "Delete", "Reset"][Int(id)] }
  func inert(_ id: UInt32) -> Bool { false }
  func nativeTarget(_ id: UInt32) -> Input? { nil }
}
final class SessionView: UIView, UIScrollViewDelegate {
  var views = [UInt32: UIView]()
  var snapshot: Snapshot? = Snapshot()
  func press(_ c: UIControl) {}
  func nativeInput(_ target: Input, _ kind: InputKind, value: String) {}
}
@main struct Observe {
  @MainActor static func main() {
    let host = SessionView()
    let scroll = SwipeScroll(frame: CGRect(x: 0, y: 0, width: 320, height: 44))
    let page = UIScrollView(frame: CGRect(x: 0, y: 0, width: 320, height: 100))
    host.addSubview(page)
    page.contentSize = CGSize(width: 320, height: 200)
    page.contentOffset.y = 100
    page.addSubview(scroll)
    host.views[5] = scroll
    scroll.tag = 5
    scroll.delegate = host
    scroll.contentInset.left = 17
    scroll.contentSize = CGSize(width: 392, height: 44)
    scroll.layoutSubviews()
    precondition(scroll.contentInset.left == 237)
    scroll.contentOffset.x = 0
    swipeOffsetWritten(host, scroll, scroll.contentOffset)
    page.frame.size.height = 200
    page.layoutIfNeeded()
    precondition(page.contentOffset.y == 0)
    precondition(scroll.tap?.opened === scroll, "resizing the page dismissed the row")
    scroll.tap?.detach()
    let labels = [UILabel(), UILabel()]
    func check(_ names: [String]) {
      _ = swipeAccessibility(host, 5) { _ in labels }
      for label in labels { precondition(label.accessibilityCustomActions?.map(\.name) == names) }
    }
    check(["Pin", "Reset", "Delete"])
    host.views[1] = UIButton()
    host.views[3] = UIButton()
    let held = labels[0].accessibilityCustomActions!
    let scene = host.snapshot!
    for disabled in [true, false] {
      scene.disabled = disabled
      scene.header.revision += 1
      _ = scroll.gestureRecognizerShouldBegin(scroll.panGestureRecognizer)
      precondition(scroll.swipeDrag?.row.leading.first?.enabled == !disabled)
      if disabled {
        precondition(labels[0].accessibilityCustomActions?.map(\.name) == ["Reset", "Delete"])
        precondition(!held[0].actionHandler!(held[0]) && held[2].actionHandler!(held[2]))
      }
      check(disabled ? ["Reset", "Delete"] : ["Pin", "Reset", "Delete"])
    }
    let replacement = UILabel()
    _ = swipeAccessibility(host, 5) { _ in [replacement] }
    precondition(labels.allSatisfy { $0.accessibilityCustomActions == nil })
    scroll.removeFromSuperview()
    precondition(replacement.accessibilityCustomActions == nil && scroll.swipeDrag == nil)
    precondition(!held[2].actionHandler!(held[2]))
    host.addSubview(scroll)
    check(["Pin", "Reset", "Delete"])
    let listen = ElementAction(name: "Listen") { _ in true }
    setElementActions(.named, [listen], on: labels[0])
    precondition(
      labels[0].accessibilityCustomActions?.map(\.name) == ["Listen", "Pin", "Reset", "Delete"])
    scene.header.revision += 1
    scroll.layoutSubviews()
    precondition(labels[0].accessibilityCustomActions?.first === listen, "the row dropped Listen")
    setElementActions(.named, [], on: labels[0])
    resetAuthoredSwipe(host, scroll)
    precondition(scroll.swipeDrag == nil && scroll.contentInset.left == 17)
    precondition(labels.allSatisfy { $0.accessibilityCustomActions == nil })
    scroll.tag = 6
    scroll.layoutSubviews()
    precondition(scroll.contentInset.left == 17)
    scene.empty = true
    let pending = SwipeRow(scene, 5)
    for travel: CGFloat in [-200, 200] {
      precondition(pending?.release(from: 0, travel: travel, width: 320).press == nil)
    }
    print("swipe reuse passed")
  }
}
