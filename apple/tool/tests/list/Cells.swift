import UIKit

struct Node {
  let frame: CGRect
  var generation: UInt32 = 1
  var flags: UInt32 = 0
}
final class Snapshot {
  var disabled: UInt32?
  var inertRow: UInt32?
  var heights: [CGFloat] = [48, 96, 48]
  /// The rows that have a view. A row that leaves gives its view to a later one.
  var built = 0..<3
  var pool = 3
  func children(_ id: UInt32) -> [UInt32] { built.map { UInt32($0 % pool + 1) } }
  func firstChild(_ id: UInt32) -> UInt32? { id + UInt32(pool) }
  func row(_ id: UInt32) -> Int { built.first { $0 % pool == (Int(id) - 1) % pool }! }
  func minY(_ row: Int) -> CGFloat { heights.prefix(row).reduce(0, +) }
  func node(_ id: UInt32) -> Node? {
    guard id > 0 else { return Node(frame: .zero) }
    let i = row(id)
    return Node(
      frame: CGRect(x: 0, y: minY(i), width: 300, height: heights[i]),
      generation: UInt32(i / pool + 1), flags: disabled == id ? SceneFlag.disabled : 0)
  }
  func nativeTarget(_ id: UInt32) -> UInt32? { id }
  func inert(_ id: UInt32) -> Bool { id == inertRow }
}

final class SessionView: UIView, UIScrollViewDelegate {
  var views: [UInt32: UIView] = [:]
  var snapshot: Snapshot? = Snapshot()
  var posts: [UInt32] = []
  var bound = true
  var chosen: Set<Int> = []
  /// The scroll reports of a drag at an edge, and how many of them ended one.
  var (scrolled, rested) = (0, 0)
  func accessState(_ id: UInt32) -> UInt32 {
    guard id > 0 else { return bound ? SceneState.boundList : 0 }
    let selected = chosen.contains(snapshot!.row(id)) ? SceneState.selected : 0
    return SceneState.selectionMode | selected
  }
  func enqueueAutoScroll(_ scroll: UIScrollView, interactive: Bool) {
    if interactive { scrolled += 1 } else { rested += 1 }
  }
  @discardableResult func nativeInput(_ id: UInt32, _ kind: SceneNativeEvent, value: String) -> Bool
  {
    precondition(kind == .controlchange && value == "true")
    posts.append(id)
    if snapshot!.pool > 3 { chosen.insert(snapshot!.row(id - UInt32(snapshot!.pool))) }
    return true
  }
}
@main @MainActor struct Cells {
  static func main() {
    let host = SessionView()
    let scroll = UIScrollView(frame: CGRect(x: 0, y: 0, width: 300, height: 300))
    let limit = scroll.panGestureRecognizer.maximumNumberOfTouches
    host.views[0] = scroll
    scroll.delegate = host
    func sync() { syncListSelection(host, [0], []) }
    sync()
    let pan = scroll.gestureRecognizers!.compactMap { $0 as? SelectionPan }.first!
    let added = UIView(frame: host.snapshot!.node(1)!.frame)
    scroll.addSubview(added)
    sync()
    let covered = scroll.hitTest(CGPoint(x: 20, y: 20), with: nil) === added
    precondition(!covered, "a remounted row covered the circle")
    pan.sweep(.began, 35, 10)
    pan.sweep(.changed, 37, 12)
    host.snapshot!.heights[0] = 64
    sync()
    pan.sweep(.changed, 51, 26)
    precondition(host.posts == [4])
    pan.sweep(.changed, 170, 145)
    precondition(host.posts == [4, 5, 6])
    // The selection was full. A new snapshot still shows the middle row unchecked.
    sync()
    pan.sweep(.ended, 110, 85)
    precondition(host.posts == [4, 5, 6, 5])
    let cell = scroll.subviews.compactMap { $0 as? UICollectionViewListCell }.first!
    for disabled in [true, false] {
      host.posts = []
      host.snapshot!.disabled = disabled ? 4 : nil
      host.snapshot!.inertRow = disabled ? nil : 4
      sync()
      precondition(!cell.isUserInteractionEnabled && cell.alpha < 1)
      pan.sweep(.began, 75, 50)
      pan.sweep(.ended, 170, 145)
      precondition(host.posts.isEmpty)
    }
    host.snapshot!.inertRow = nil
    sync()
    precondition(cell.isUserInteractionEnabled && cell.alpha == 1)
    resetListSelection(scroll)
    precondition(pan.view == nil && scroll.panGestureRecognizer.maximumNumberOfTouches == limit)
    sync()
    host.bound = false
    sync()
    precondition(scroll.panGestureRecognizer.maximumNumberOfTouches == limit)
    precondition(!scroll.subviews.contains { $0 is UICollectionViewListCell })
    for up in [false, true] {
      // The last one stands for a list that loses its binding during the drag.
      for ending in [UIGestureRecognizer.State.ended, .cancelled, .possible] {
        holdAtEdge(up, ending)
      }
    }
  }

  /// Five of sixty rows fit between the bars. The fingers rest near an edge while the list
  /// scrolls under them, for twenty rows or to its end.
  static func holdAtEdge(_ up: Bool, _ ending: UIGestureRecognizer.State) {
    let host = SessionView()
    let scene = host.snapshot!
    scene.heights = (0..<60).map { $0 % 7 == 3 ? 30 : 48 }
    scene.pool = 40
    let scroll = UIScrollView(frame: CGRect(x: 0, y: 0, width: 300, height: 280))
    scroll.contentInset = UIEdgeInsets(top: 20, left: 0, bottom: 20, right: 0)
    scroll.contentSize = CGSize(width: 300, height: scene.minY(60))
    host.views[0] = scroll
    scroll.delegate = host
    func build() {
      let port = scroll.bounds
      let first = (0..<60).first { scene.minY($0 + 1) > port.minY }!
      let last = (0..<60).last { scene.minY($0) < port.maxY }!
      scene.built = first..<min(60, last + 1)
      syncListSelection(host, [0], [])
    }
    scroll.contentOffset.y = up ? scroll.contentSize.height - 260 : -20
    build()
    let pan = scroll.gestureRecognizers!.compactMap { $0 as? SelectionPan }.first!
    func y(_ finger: CGFloat) -> CGFloat { scroll.bounds.minY + finger }
    // Near the edge of the visible part, or so deep that the list outruns its rows.
    let depth: CGFloat = ending == .cancelled ? 48 : 30
    let edge = up ? depth : 280 - depth
    let end = up ? 0 : 59
    pan.sweep(.began, y(150), 0)
    pan.scroll(for: 0.032)
    precondition(host.scrolled == 0, "the list moved before the fingers reached the edge")
    pan.sweep(.changed, y(edge), 0)
    var (ticks, measured) = (0, 1)
    while ending == .cancelled ? !host.chosen.contains(end) : host.posts.count < 20 {
      ticks += 1
      precondition(ticks < 900, "the drag stopped at \(host.chosen.sorted())")
      pan.scroll(for: 0.032)
      // Once the list outruns every row.
      if ticks == 9 {
        scene.built = 0..<0
        syncListSelection(host, [0], [])
      }
      // The core builds the next rows a few frames later. A row above that turns out to be
      // small moves the others, and the list keeps the reader's place.
      guard ticks % 4 == 0 else { continue }
      if ticks % 8 == 0, measured < scene.built.lowerBound {
        let less = scene.heights[measured] - 10
        scene.heights[measured] = 10
        scroll.contentSize.height -= less
        scroll.contentOffset.y -= less
        measured += 1
      }
      build()
    }
    let rows = host.chosen.sorted()
    precondition(rows == Array(rows[0]...rows.last!), "a row was left out: \(rows)")
    precondition(host.posts.count == rows.count, "a row was posted twice")
    precondition(host.rested == 0)
    if ending == .cancelled {
      for _ in 0..<30 { pan.scroll(for: 0.032) }
      let limit = up ? -20 : scroll.contentSize.height - 260
      precondition(scroll.contentOffset.y == limit, "the list left its end")
    }
    if ending == .possible {
      host.bound = false
      syncListSelection(host, [0], [])
      precondition(host.rested == 0, "the report came while the scene was applied")
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.05))
      precondition(host.rested == 1 && pan.view == nil)
      return
    }
    pan.sweep(ending, y(edge), 0)
    let (offset, posts) = (scroll.contentOffset, host.posts.count)
    build()
    pan.scroll(for: 0.032)
    precondition(scroll.contentOffset == offset && host.rested == 1, "the list scrolls on")
    precondition(host.posts.count == posts)
  }
}
