enum SceneTable { case scrollposition }
struct Revision {
  let scroll_positions: [ExactSceneScrollPosition]
  var nodes = [Node]()
}

func checkPositionChanges() {
  let snapshot = Snapshot()
  let both = ExactSceneScrollPosition(node: 1, axes: 3, left: 0, top: 90)
  func change(_ next: ExactSceneScrollPosition?) -> [UInt32] {
    let revision = Revision(scroll_positions: next.map { [$0] } ?? [])
    let pending = ScrollPositionWrites(revision, snapshot)
    snapshot.position = next
    return pending.writes.map(\.axes)
  }
  precondition(change(both) == [3])
  precondition(change(both).isEmpty)
  var top = both
  top.axes = 2
  precondition(change(top).isEmpty)
  precondition(change(both) == [1])
  precondition(change(nil).isEmpty)
  precondition(change(both) == [3])
  let replacement = Node(node: 1, kind: SceneKind.scroll.rawValue, generation: 2)
  let pending = ScrollPositionWrites(Revision(scroll_positions: [], nodes: [replacement]), snapshot)
  precondition(pending.writes.map(\.axes) == [3])
}

final class RecordingScroll: UIScrollView {
  var flashes: [CGSize] = []
  override func flashScrollIndicators() {
    flashes.append(contentSize)
    super.flashScrollIndicators()
  }
  var animations: [Bool] = []
  override func setContentOffset(_ point: CGPoint, animated: Bool) {
    animations.append(animated && UIView.areAnimationsEnabled)
    super.setContentOffset(point, animated: false)
  }
}

enum SceneFlag { static let scrolls: UInt32 = 1 }
extension Node { var flags: UInt32 { SceneFlag.scrolls } }
extension Snapshot { func inert(_ id: UInt32) -> Bool { false } }

final class SessionView {
  let snapshot: Snapshot? = Snapshot()
  var views: [UInt32: UIView] = [:]
}

@main
struct ScrollPositionProbe {
  @MainActor static func main() {
    checkPositionChanges()
    let scroll = RecordingScroll(frame: CGRect(x: 0, y: 0, width: 100, height: 100))
    scroll.contentSize = CGSize(width: 500, height: 500)
    scroll.contentInset = UIEdgeInsets(top: 10, left: 5, bottom: 20, right: 15)
    let host = SessionView()
    host.views[1] = scroll
    let snapshot = Snapshot()
    func publish(_ left: Float, _ top: Float, replacing: Bool = false, axes: UInt32 = 3) {
      let row = ExactSceneScrollPosition(node: 1, axes: axes, left: left, top: top)
      let writes = ScrollPositionWrites(
        Revision(scroll_positions: [row]), snapshot, replacing: replacing ? [1] : [])
      snapshot.position = row
      writes.apply(to: host)
    }

    publish(30, 50)
    precondition(scroll.contentOffset == CGPoint(x: 25, y: 40))

    // A swipe moves UIKit without changing the authored offsets. Count republishes those offsets.
    let swiped = CGPoint(x: 120, y: 160)
    scroll.setContentOffset(swiped, animated: false)
    publish(30, 50)
    precondition(scroll.contentOffset == swiped)
    publish(0, 50)
    precondition(scroll.contentOffset == CGPoint(x: -5, y: 160))
    scroll.setContentOffset(swiped, animated: false)
    publish(0, 600)
    precondition(scroll.contentOffset == CGPoint(x: 120, y: 420))
    publish(0, 600, replacing: true)
    precondition(scroll.contentOffset == CGPoint(x: -5, y: 420))
    scroll.animations.removeAll()
    publish(30, 0, replacing: true, axes: 4)
    UIView.performWithoutAnimation { publish(40, 0, axes: 4) }
    publish(40, 0, axes: 4)
    precondition(scroll.animations == [false, !UIAccessibility.isReduceMotionEnabled])
    precondition(scroll.contentOffset == CGPoint(x: 35, y: 420))

    // `scroll-start="end"` asks for the end once. Later content leaves the reader in place.
    publish(.greatestFiniteMagnitude, 0, replacing: true, axes: 1)
    precondition(scroll.contentOffset == CGPoint(x: 415, y: 420))
    scroll.setContentOffset(swiped, animated: false)
    scroll.contentSize.width = 600
    publish(.greatestFiniteMagnitude, 0, axes: 1)
    precondition(scroll.contentOffset == swiped)
    let window = UIWindow(frame: scroll.bounds)
    window.isHidden = false
    let answer = RecordingScroll(frame: window.bounds)
    window.addSubview(answer)
    host.views[2] = answer
    answer.contentSize = answer.bounds.size
    flashIndicators(host, 2)
    answer.contentSize.height += 400
    answer.contentOffset.y = 20
    flashIndicators(host, 2)
    precondition(answer.contentOffset.y == 20 && answer.animations.isEmpty)
    answer.showsVerticalScrollIndicator = false
    flashIndicators(host, 2)
    answer.showsVerticalScrollIndicator = true
    answer.isHidden = true
    flashIndicators(host, 2)
    answer.isHidden = false
    host.views[2] = nil
    flashIndicators(host, 2)
    precondition(answer.flashes == [answer.contentSize])
    print("scroll positions passed")
  }
}
