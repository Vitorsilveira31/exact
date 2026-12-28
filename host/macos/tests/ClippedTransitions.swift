import AppKit

enum SceneTable: UInt32 { case transform, effect }
enum SceneFlag { static let scrolls: UInt32 = 1 }
enum SceneRole { case list, listitem }
struct Revision {
  var nodes: [ExactSceneNode] = []
  var children: [UInt32] = []
  var header = ExactSceneHeader()
  var transforms: [ExactSceneTransform] = []
  var effects: [ExactSceneEffect] = []
  var removals: [ExactSceneRemoval] = []
}
final class Snapshot {
  func children(_ id: UInt32) -> [UInt32] { id == 0 ? [2, 3] : id == 2 ? [1] : [] }
  func role(_ id: UInt32) -> SceneRole { id == 0 ? .list : .listitem }
  func parent(_ id: UInt32) -> Int64 { 0 }
  var transform = ExactSceneTransform()
  func hasTable(_ table: SceneTable) -> Bool { table == .transform }
  func node(_ id: UInt32) -> ExactSceneNode? { ExactSceneNode() }
  func row(_ id: UInt32, _ table: SceneTable) -> ExactSceneTransform? { transform }
}
func skipsTransitions(_: SessionView) -> Bool { false }
let macScaleKeyframes = false
struct MacScaleSample { let value: CGFloat? }
final class SceneLayerNode: NSView {
  override var isFlipped: Bool { true }
  let nodeId: UInt32 = 2
}
final class SessionView: NSView {
  override var isFlipped: Bool { true }
  var views: [UInt32: NSView] = [:]
  var layoutViewport = MacLayoutViewport()
  let placementScale: CGFloat = 1
  let textScale: CGFloat = 1
  var fades: SessionView { self }
  func scale(_ id: UInt32, at: Double = 0, resting: CGFloat) -> CGFloat? { nil }
  var origin = CGPoint.zero
  func placement(_ id: UInt32, in _: Snapshot) -> (NSView, CGRect, CGPoint, PixelGrid) {
    (self, .zero, origin, PixelGrid())
  }
}
struct PixelGrid {
  func snap(_ value: CGFloat) -> CGFloat { floor(value + 0.5) }
}
struct MacHeights {
  static func drop(_ view: NSView) {}
  func placing(_ id: UInt32, _ view: NSView, _ row: ExactSceneTransform?) {}
  func follow(
    _ box: NSView, _ timing: ExactSceneTransitionTiming, _ now: CFTimeInterval,
    _ host: SessionView, _ snapshot: Snapshot
  ) {}
  func mirror(_ view: NSView, _ host: SessionView) {}
}
func appOuterShadowCarriers(_ host: SessionView, _ id: UInt32) -> [NSView] { [] }

MainActor.assumeIsolated {
  _ = NSApplication.shared
  let host = SessionView(frame: NSMakeRect(0, 0, 160, 160))
  let list = SessionView(frame: NSMakeRect(0, 0, 160, 1200))
  let row = NSView(frame: .zero)
  let scroll = NSScrollView(frame: host.bounds)
  host.wantsLayer = true
  row.wantsLayer = true
  scroll.documentView = list
  host.addSubview(scroll)
  list.addSubview(row)
  host.views[1] = row
  _ = host.layoutViewport.changed(host)
  let snapshot = Snapshot()
  snapshot.transform.scale = 1
  snapshot.transform.scale_y = 1
  snapshot.transform.transitions = 16
  snapshot.transform.layout_timing.duration = 1
  var revision = Revision()
  revision.header.whole = 1
  let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
  @MainActor func move(from start: CGFloat, to end: CGFloat, visible: Bool) {
    row.layer!.removeAllAnimations()
    _ = placeMacView(row, NSMakeRect(0, start, 80, 40), 1, snapshot)
    let changes = MacTransitions(host, snapshot, revision)
    _ = placeMacView(row, NSMakeRect(40, end, 80, 40), 1, snapshot)
    changes.apply(host, snapshot)
    let active = row.layer!.animation(forKey: "exact.layout.position.x") != nil
    precondition(
      active == (visible && !reduced), "unexpected layout animation from \(start) to \(end)")
    precondition(row.frameRotation != 0 || row.frame.minX == 40 && row.frame.minY == end)
  }
  scroll.contentView.scroll(to: CGPoint(x: 0, y: 400))
  move(from: 20, to: 420, visible: true)
  move(from: 420, to: 800, visible: true)
  move(from: 800, to: 820, visible: false)
  scroll.contentView.scroll(to: CGPoint(x: 0, y: 800))
  precondition(
    !row.visibleRect.isEmpty && row.layer!.animation(forKey: "exact.layout.position.y") == nil)
  scroll.contentView.scroll(to: CGPoint(x: 0, y: 400))
  move(from: 380, to: 540, visible: true)
  // Neither end shows, but the way between them does.
  move(from: 20, to: 900, visible: true)
  // Turned by a quarter, the row covers 330 to 410.
  snapshot.transform.angle = 90
  move(from: 345, to: 350, visible: true)
  snapshot.transform.angle = 0

  // A row slides out from 420 to 800. Its next place decides nothing while it still shows.
  if !reduced {
    let window = NSWindow(
      contentRect: host.frame, styleMask: .borderless, backing: .buffered, defer: false)
    window.contentView = host
    window.orderFrontRegardless()
    host.layer!.speed = 0
    for (elapsed, shows) in [(0.3, true), (0.9, false)] {
      move(from: 420, to: 800, visible: true)
      CATransaction.flush()
      host.layer!.timeOffset += elapsed
      CATransaction.flush()
      let changes = MacTransitions(host, snapshot, revision)
      _ = placeMacView(row, NSMakeRect(40, 820, 80, 40), 1, snapshot)
      changes.apply(host, snapshot)
      let slides = row.layer!.animation(forKey: "exact.layout.position.y") != nil
      precondition(slides == shows, "a slide after \(elapsed) seconds")
    }
    row.layer!.removeAllAnimations()
    host.layer!.speed = 1
    host.layer!.timeOffset = 0
  }

  // A box slides down 50 points. Its row slides up by the same amount,
  // so the row stays just below the clip throughout the change.
  let box = SceneLayerNode(frame: .zero)
  box.wantsLayer = true
  list.addSubview(box)
  let content = SessionView(frame: NSMakeRect(0, 0, 160, 350))
  box.addSubview(content)
  content.addSubview(row)
  host.views[2] = box
  @MainActor func carry(_ start: CGFloat, compensates: Bool) {
    box.layer!.removeAllAnimations()
    row.layer!.removeAllAnimations()
    _ = placeMacView(box, NSMakeRect(0, 400, 160, 350), 2, snapshot)
    _ = placeMacView(row, NSMakeRect(0, start, 80, 40), 1, snapshot)
    let changes = MacTransitions(host, snapshot, revision)
    _ = placeMacView(box, NSMakeRect(0, 450, 160, 350), 2, snapshot)
    _ = placeMacView(row, NSMakeRect(0, start - 50, 80, 40), 1, snapshot)
    changes.apply(host, snapshot)
    func offset(_ view: NSView) -> CGFloat {
      let slide = view.layer!.animation(forKey: "exact.layout.position.y") as? CABasicAnimation
      return (slide?.fromValue as? CGFloat) ?? 0
    }
    precondition(offset(box) == (reduced ? 0 : -50))
    precondition(offset(row) == (compensates && !reduced ? 50 : 0), "row carried into view")
  }
  carry(160, compensates: true)
  carry(220, compensates: false)

  // The next change places only the row, while the box is still on its way.
  if !reduced {
    host.layer!.speed = 0
    for (elapsed, shows) in [(0.1, true), (1.1, false)] {
      carry(160, compensates: true)
      CATransaction.flush()
      host.layer!.timeOffset += elapsed
      CATransaction.flush()
      revision.header.whole = 0
      var changes = MacTransitions(host, snapshot, revision)
      changes.placing(host, snapshot, 1)
      revision.header.whole = 1
      _ = placeMacView(row, NSMakeRect(0, 112, 80, 40), 1, snapshot)
      changes.apply(host, snapshot)
      let slides = row.layer!.animation(forKey: "exact.layout.position.y") != nil
      precondition(slides == shows, "a carried slide after \(elapsed) seconds")
    }
    host.layer!.speed = 1
    host.layer!.timeOffset = 0
  }
  list.addSubview(row)
  box.removeFromSuperview()
  host.views[2] = nil

  // An outer scroller exposes only the first half of the inner viewport.
  let outer = NSScrollView(frame: NSMakeRect(0, 0, 160, 80))
  let page = SessionView(frame: NSMakeRect(0, 0, 160, 400))
  host.addSubview(outer)
  outer.documentView = page
  page.addSubview(scroll)
  outer.contentView.scroll(to: .zero)
  move(from: 420, to: 430, visible: true)
  move(from: 500, to: 510, visible: false)
  outer.removeFromSuperview()

  // A 100 by 60 box about (80, 80).
  host.addSubview(row)
  row.layer!.removeAllAnimations()
  @MainActor func scale(_ x: Float, _ y: Float, _ width: CGFloat = 100) {
    let changes = MacTransitions(host, snapshot, revision)
    snapshot.transform.scale = x
    snapshot.transform.scale_y = y
    _ = placeMacView(row, NSMakeRect(30, 50, width, 60), 1, snapshot)
    changes.apply(host, snapshot)
  }
  snapshot.transform.transitions = 0
  scale(1, 0.5)
  for (y, hits) in [(CGFloat(66), true), (94, true), (64, false), (96, false)] {
    precondition((row.hitTest(NSMakePoint(80, y)) != nil) == hits, "a press at \(y)")
  }
  scale(-1, 0.5)
  precondition(row.frame == NSMakeRect(30, 65, 100, 30) && row.frameRotation == 0)
  snapshot.transform.transitions = 1
  snapshot.transform.scale_timing.duration = 1
  if !reduced {
    host.layer!.speed = 0
    // A transition reads the clock that the last commit left.
    CATransaction.flush()
    @MainActor func shows(_ width: CGFloat, _ height: CGFloat, _ step: String) {
      CATransaction.flush()
      host.layer!.timeOffset += 0.5
      CATransaction.flush()
      let box = row.layer!.presentation()!.frame
      let wanted = NSMakeRect(80 - width / 2, 80 - height / 2, width, height)
      precondition(
        abs(box.minX - wanted.minX) < 0.01 && abs(box.minY - wanted.minY) < 0.01
          && abs(box.width - width) < 0.01 && abs(box.height - height) < 0.01,
        "\(step) showed \(box)")
    }
    scale(0, 1)
    scale(1, 1)
    shows(50, 60, "half way from no width")
    // The two factors are one property, so the new target starts both again.
    scale(1, 0.5)
    shows(75, 45, "half way from there")
    shows(100, 30, "the end")
    // The host has not placed a box that appears with a zero factor.
    row.layer!.removeAllAnimations()
    row.setFrameSize(.zero)
    row.setBoundsSize(.zero)
    snapshot.transform.scale = 0
    scale(1, 0.5)
    shows(50, 30, "half way from a first placement")
    // A resize ends a running change of the height alone.
    row.layer!.removeAllAnimations()
    scale(1, 1)
    precondition(row.layer!.animation(forKey: "exact.transform.scale.x") == nil)
    scale(1, 1, 80)
    let running = row.layer!.animationKeys() ?? []
    precondition(!running.contains("exact.transform.scale.y"), "a resized box still ran \(running)")
  }
}

MainActor.assumeIsolated {
  let host = SessionView(frame: NSMakeRect(0, 0, 300, 300))
  let wrapper = SceneLayerNode(frame: NSMakeRect(0, 40, 300, 40))
  let word = SceneLayerNode(frame: wrapper.bounds)
  word.wantsLayer = true
  host.addSubview(wrapper)
  wrapper.addSubview(word)
  host.views = [1: word, 2: wrapper, 3: wrapper]
  _ = host.layoutViewport.changed(host)
  let snapshot = Snapshot()
  snapshot.transform.scale = 1
  snapshot.transform.scale_y = 1
  snapshot.transform.transitions = 16
  snapshot.transform.layout_timing.duration = 0.6
  @MainActor func displacement(_ order: [UInt32]) -> CGFloat? {
    word.layer!.removeAllAnimations()
    wrapper.setFrameOrigin(NSPoint(x: 0, y: 40))
    var revision = Revision()
    var list = ExactSceneNode()
    list.flags = SceneFlag.scrolls
    list.children_count = UInt32(order.count)
    var row = ExactSceneNode()
    row.node = 2
    row.children_count = 1
    row.y = 160
    revision.nodes = [list, row]
    revision.children = order
    let changes = MacTransitions(host, snapshot, revision)
    wrapper.setFrameOrigin(NSPoint(x: 0, y: 200))
    changes.apply(host, snapshot)
    let move = word.layer?.animation(forKey: "exact.layout.position.y") as? CABasicAnimation
    return move?.fromValue as? CGFloat
  }
  precondition(displacement([2, 3]) == nil, "height correction slid a word")
  precondition(displacement([4, 2]) == nil, "scrolling slid a retained word")
  let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
  precondition(displacement([3, 2]) == (reduced ? nil : -160))

  // Without a view for the wrapper, the word itself moves in the list, by whole pixels.
  host.views[2] = nil
  let list = SceneLayerNode(frame: host.bounds)
  list.wantsLayer = true
  host.addSubview(list)
  list.addSubview(word)
  @MainActor func correction(_ offset: Float, from start: CGFloat, to end: CGFloat) -> CGFloat? {
    word.layer!.removeAllAnimations()
    word.setFrameOrigin(NSPoint(x: 0, y: start))
    var revision = Revision()
    var row = ExactSceneNode()
    row.node = 2
    row.children_count = 1
    row.y = offset
    revision.nodes = [row]
    let changes = MacTransitions(host, snapshot, revision)
    word.setFrameOrigin(NSPoint(x: 0, y: end))
    changes.apply(host, snapshot)
    let move = word.layer?.animation(forKey: "exact.layout.position.y") as? CABasicAnimation
    return move?.fromValue as? CGFloat
  }
  host.origin.y = 0.25
  let slid = correction(20.25, from: 0, to: 21)
  precondition(slid == nil, "a rounded correction slid a word by \(slid ?? 0)")
}
