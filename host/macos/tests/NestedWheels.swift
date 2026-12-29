import AppKit

@MainActor private func checkRoundedScrollClip(_ root: NSView) {
  checkShelf(root)
  let scroll = SceneScrollView(nodeId: 101)
  let border = NSEdgeInsets(top: 2, left: 3, bottom: 4, right: 5)
  scroll.applyRoundedClip(radius: 16, border: border)
  root.addSubview(scroll)
  defer { scroll.removeFromSuperview() }
  func hit(_ x: CGFloat, _ y: CGFloat) -> Bool {
    scroll.hitTest(scroll.convert(CGPoint(x: x, y: y), to: root)) != nil
  }
  guard let mask = scroll.layer?.mask as? CAShapeLayer else { fatalError("missing scroll clip") }
  for size in [NSMakeSize(180, 120), NSMakeSize(300, 180), NSMakeSize(94, 72)] {
    scroll.frame = NSRect(origin: CGPoint(x: 31, y: 26), size: size)
    root.layoutSubtreeIfNeeded()
    let inset = NSMakeRect(3, 2, size.width - 8, size.height - 6)
    guard mask.frame == scroll.bounds, let path = mask.path, path.boundingBox == inset else {
      fatalError("scroll clip missed placement at \(size)")
    }
    precondition(mask.contentsScale == root.window!.backingScaleFactor)
    precondition(hit(size.width / 2, size.height / 2))
    guard !hit(4, 3), !hit(1, 32) else { fatalError("clipped scroll area captured a hit") }
    scroll.updateExtent(NSMakeSize(size.width, 800))
    scroll.contentView.scrollToPosition(NSMakePoint(0, 64))
    scroll.applyRoundedClip(radius: 16, border: border)
    scroll.needsLayout = true
    root.layoutSubtreeIfNeeded()
    precondition(mask.path === path, "stationary clip rebuilt while scrolling")
  }
  scroll.applyRoundedClip(radius: 1, border: border)
  precondition(hit(4, 3) && !hit(1, 32))
  scroll.applyRoundedClip(radius: 2, border: NSEdgeInsets())
  precondition(hit(1, 32))
  scroll.fill = (0xff00_00ff, 0xff00_00ff)
  scroll.resetForRecycle(oldId: 101, newId: 102, host: nil)
  precondition(scroll.layer?.mask == nil && scroll.fill == (0, 0) && hit(1, 1))
}

/// Moving a list lays a strip in it out again only if the strip has changed.
@MainActor private func checkMovedStrip(in root: NSView) {
  let list = SceneScrollView(nodeId: 40, frame: NSRect(x: 0, y: 0, width: 200, height: 100))
  let strip = SceneScrollView(nodeId: 41, frame: NSRect(x: 0, y: 0, width: 200, height: 50))
  root.addSubview(list)
  defer { list.removeFromSuperview() }
  list.flippedDoc.addSubview(strip)
  list.updateExtent(CGSize(width: 200, height: 600))
  strip.updateExtent(CGSize(width: 600, height: 50))
  root.layoutSubtreeIfNeeded()
  for y: CGFloat in [8, 16, 24] {
    list.moveClip(to: NSPoint(x: 0, y: y))
    precondition(!strip.needsLayout, "a strip that only moved was laid out")
    root.layoutSubtreeIfNeeded()
  }
  strip.flippedDoc.setFrameSize(NSSize(width: 700, height: 50))
  strip.needsLayout = false
  list.moveClip(to: NSPoint(x: 0, y: 32))
  precondition(strip.needsLayout, "a strip with other content was not laid out")
  root.layoutSubtreeIfNeeded()
}

@MainActor private func checkNestedWheels(in root: NSView) {
  checkMovedStrip(in: root)
  final class CountingClip: NSClipView {
    var rangeReads = 0
    override var documentRect: NSRect {
      rangeReads += 1
      return super.documentRect
    }
  }
  let bounds = NSRect(x: 0, y: 0, width: 200, height: 100)
  let first = SceneScrollView(nodeId: 30, frame: bounds)
  let second = SceneScrollView(nodeId: 31, frame: bounds)
  let strip = SceneScrollView(nodeId: 32, frame: bounds)
  let clip = CountingClip(frame: bounds)
  strip.contentView = clip
  strip.documentView = strip.flippedDoc
  for list in [first, second] {
    root.addSubview(list)
    list.updateExtent(CGSize(width: 200, height: 600))
  }
  defer {
    first.removeFromSuperview()
    second.removeFromSuperview()
  }
  first.flippedDoc.addSubview(strip)
  strip.updateExtent(CGSize(width: 600, height: 100))
  root.layoutSubtreeIfNeeded()

  func wheel(
    _ phase: CGScrollPhase?, x: Int32 = 0, y: Int32 = 0, momentum: CGMomentumScrollPhase = .none
  ) {
    let raw = CGEvent(
      scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2,
      wheel1: y, wheel2: x, wheel3: 0)!
    raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase?.rawValue ?? 0))
    raw.setIntegerValueField(.scrollWheelEventMomentumPhase, value: Int64(momentum.rawValue))
    strip.scrollWheel(with: NSEvent(cgEvent: raw)!)
  }

  wheel(.began)
  wheel(.changed)
  precondition(strip.wheelState.pendingBeganDecision)
  precondition(first.wheels.isEmpty && strip.wheels.isEmpty)
  wheel(.changed, y: -12)
  precondition(first.wheelState.latchedToSelf && strip.wheelState.momentumChained)
  clip.rangeReads = 0
  wheel(.changed, x: -30)
  precondition(clip.rangeReads == 0, "a latched drag measured the strip again")
  second.flippedDoc.addSubview(strip)
  wheel(.ended)
  precondition(!first.wheelState.latchedToSelf, "scroll end missed the original list")
  precondition(!second.wheelState.momentumChained, "scroll end moved to the new list")
  clip.rangeReads = 0
  wheel(nil, x: -12, momentum: .begin)
  // Core Graphics uses 2 for kCGMomentumScrollPhaseContinue.
  let continuing = CGMomentumScrollPhase(rawValue: 2)!
  for _ in 0..<32 { wheel(nil, x: -8, momentum: continuing) }
  wheel(nil, momentum: .end)
  precondition(clip.rangeReads == 0 && !strip.wheelState.momentumChained)
  precondition(first.wheels.prefix(4).map(\.phase) == [.began, .changed, .changed, .ended])
  precondition(first.wheels[1].scrollingDeltaY == -12 && first.wheels[2].scrollingDeltaX == -30)
  precondition(first.wheels.count == 38 && first.wheels[4].momentumPhase == .began)
  precondition(first.wheels[5...36].allSatisfy { $0.momentumPhase == .changed })
  precondition(first.wheels.last?.momentumPhase == .ended)
  precondition(second.wheels.isEmpty && strip.wheels.isEmpty)

  wheel(.began)
  wheel(nil, y: -10)
  precondition(strip.wheelState.pendingBeganDecision, "wheel input discarded the held start")
  wheel(.changed, x: -20)
  precondition(strip.wheelState.latchedToSelf, "horizontal movement escaped the strip")
  precondition(strip.wheels.map(\.phase) == [.began, .changed])
  precondition(second.wheels.count == 1 && second.wheels[0].phase.isEmpty)
  wheel(.ended)
  wheel(.began, y: -12)
  precondition(second.wheelState.latchedToSelf)
  wheel(.ended)
  wheel(nil, x: -10)
  precondition(strip.wheelState.momentumChained, "wheel input broke momentum routing")
  wheel(nil, y: -10, momentum: .begin)
  wheel(nil, momentum: .end)
  precondition(!strip.wheelState.momentumChained)

  wheel(.began, y: -12)
  let beforeReuse = second.wheels.count
  second.resetForRecycle(oldId: 31, newId: 33, host: nil)
  wheel(.changed, y: -12)
  precondition(
    !second.wheelState.latchedToSelf && !second.wheelState.momentumChained,
    "gesture reached a recycled list")
  wheel(.ended)
  wheel(nil, y: -12, momentum: .begin)
  wheel(nil, momentum: .end)
  precondition(second.wheels.count == beforeReuse, "momentum reached a recycled list")
  wheel(.began)
  wheel(.cancelled)
  precondition(!strip.wheelState.pendingBeganDecision && !strip.wheelState.momentumChained)

  // A release need not have a momentum tail. After a move between lists,
  // the next drag can reach the strip without a start.
  wheel(.began, y: -14)
  wheel(.ended)
  let released = second.wheels.count
  first.flippedDoc.addSubview(strip)
  let local = strip.wheels.count
  wheel(.changed, x: -12)
  guard strip.wheels.count == local + 1 && second.wheels.count == released else {
    fatalError("a horizontal drag went to the previous list after release")
  }
  wheel(.ended)
  wheel(.began, y: -14)
  wheel(.ended)
  let former = first.wheels.count
  second.flippedDoc.addSubview(strip)
  wheel(.changed)
  wheel(.changed, y: -16)
  guard second.wheels.count == released + 1 && first.wheels.count == former else {
    fatalError("a vertical drag missed the new enclosing list after release")
  }
  wheel(.cancelled)

  wheel(.began, y: -12)
  wheel(.ended)
  let afterRelease = second.wheels.count
  wheel(.cancelled)
  precondition(
    !strip.wheelState.momentumChained && second.wheels.count == afterRelease,
    "a cancelled new gesture kept the previous destination")

  // A view that starts receiving events mid-gesture has no saved start.
  wheel(.changed, y: -12)
  precondition(second.wheelState.latchedToSelf, "first movement missed the enclosing list")
  wheel(.cancelled)
  precondition(!second.wheelState.latchedToSelf && !strip.wheelState.momentumChained)
  wheel(.began, x: -20)
  precondition(strip.wheelState.latchedToSelf)
  wheel(.changed, y: -14)
  precondition(strip.wheelState.latchedToSelf && !second.wheelState.latchedToSelf)
  wheel(.cancelled)
  precondition(!strip.wheelState.latchedToSelf)

  let parentCount = second.wheels.count
  let stripCount = strip.wheels.count
  for policy: UInt32 in [1, 2] {
    strip.overscrollY = policy
    wheel(.began)
    wheel(.changed, y: -12)
    wheel(.changed, x: -12)
    wheel(.ended)
    wheel(nil, y: -8, momentum: .begin)
    wheel(nil, momentum: .end)
    wheel(nil, y: -8)
    precondition(second.wheels.count == parentCount && strip.wheels.count == stripCount)
    // AppKit shows its scrollers for resting fingers and needs the end of that rest.
    wheel(.mayBegin)
    wheel(.cancelled)
    precondition(
      strip.wheels.suffix(2).map(\.phase) == [.mayBegin, .cancelled],
      "a held gesture took the end of a later rest")
    strip.wheels.removeLast(2)
  }
  wheel(.began, x: 10)
  wheel(.ended)
  precondition(second.wheels.count == parentCount + 2, "horizontal edge stopped chaining")
  strip.updateExtent(CGSize(width: 600, height: 400))
  for policy: UInt32 in [1, 2] {
    strip.overscrollY = policy
    precondition(strip.verticalScrollElasticity == (policy == 1 ? .automatic : .none))
    wheel(.began, y: 10)
    wheel(.ended)
  }
  precondition(strip.wheels.count == stripCount + 4, "scrollable child lost its native gesture")
  strip.resetForRecycle(oldId: 32, newId: 34, host: nil)
  precondition(strip.verticalScrollElasticity == .automatic)
  wheel(nil, y: 10)
  precondition(second.wheels.count == parentCount + 3, "recycled view kept containment")
}

@MainActor private func checkShelf(_ root: NSView) {
  let pane = NSView(frame: NSMakeRect(0, 0, 300, 134))
  pane.wantsLayer = true
  pane.clipsToBounds = true
  root.addSubview(pane)
  defer { pane.removeFromSuperview() }
  let shelf = SceneScrollView(nodeId: 102)
  shelf.applyRoundedClip(radius: 0, border: NSEdgeInsets(), margin: CGSize(width: 0, height: 8))
  pane.addSubview(shelf)
  shelf.frame = NSMakeRect(0, 10, 300, 120)
  shelf.updateExtent(NSMakeSize(875, 120))
  let shadow = NSView(frame: NSMakeRect(0, -10, 875, 140))
  shadow.wantsLayer = true
  shadow.layer!.backgroundColor = NSColor.black.cgColor
  shelf.flippedDoc.addSubview(shadow)
  root.layoutSubtreeIfNeeded()
  // Display attaches the document's backing layer to the clip view.
  root.window!.display()
  for x: CGFloat in [0, 175] {
    shelf.moveClip(to: NSPoint(x: x, y: 0))
    precondition(shelf.contentView.bounds == NSMakeRect(x, 0, 300, 120))
    precondition(shelf.contentView.scrollRange.maxX == 575)
    precondition(shelf.hitTest(NSPoint(x: 60, y: 11)) != nil)
    precondition(shelf.hitTest(NSPoint(x: 60, y: 6)) == nil)
    let ctx = CGContext(
      data: nil, width: 300, height: 134, bitsPerComponent: 8, bytesPerRow: 300,
      space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.none.rawValue)!
    ctx.setFillColor(gray: 1, alpha: 1)
    ctx.fill(pane.bounds)
    pane.layer!.render(in: ctx)
    let column = ctx.data!.assumingMemoryBound(to: UInt8.self)
    // The pane leaves four points above and ten below. The shelf allows only eight below.
    let height = (0..<134).filter { column[300 * $0 + 60] == 0 }.count
    precondition(height == 132, "shelf painted \(height) points at offset \(x)")
  }
  let border = NSEdgeInsets(top: 2, left: 2, bottom: 2, right: 2)
  shelf.applyRoundedClip(radius: 0, border: border, margin: CGSize(width: 0, height: 8))
  precondition(shelf.hitTest(NSPoint(x: 60, y: 11)) === shelf, "the border lost its wheel")
  precondition(shelf.hitTest(NSPoint(x: 60, y: 6)) == nil)
  shelf.resetForRecycle(oldId: 102, newId: 103, host: nil)
  precondition(shelf.contentView.clipsToBounds && shelf.layer?.mask == nil)
}
