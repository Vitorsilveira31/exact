extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func view(_ name: String) -> NSView {
      guard
        let view = host.testIds.first(where: { $0.value == name }).flatMap({ host.views[$0.key] })
      else { fatalError("no \(name)") }
      return view
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > deadline { fatalError("no \(label)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    window.alphaValue = 0
    window.orderFront(nil)
    until("the boxes") {
      window.displayIfNeeded()
      return host.testIds.values.contains("below")
        && ["panel", "drawer", "corner"].allSatisfy {
          (view($0) as? SceneBoxView)?.fillLayer != nil
        }
    }
    if NSWorkspace.shared.accessibilityDisplayShouldReduceMotion {
      view("go").accessibilityPerformPress()
      until("the new height") { view("card").bounds.height == 180 }
      precondition(
        ["card", "drawer", "mix", "below"].allSatisfy {
          view($0).layer?.animationKeys()?.contains { $0.hasPrefix("exact.") } != true
        })
      return window.orderOut(nil)
    }

    guard var root = view("card").layer else { fatalError("no layer") }
    while let parent = root.superlayer { root = parent }
    // Core Animation plays the same clocks on layers of its own. They give the expected values.
    let spring = CALayer()
    let ease = CALayer()
    let even = CALayer()
    for layer in [spring, ease, even] { root.addSublayer(layer) }
    root.speed = 0
    root.timeOffset = 100
    CATransaction.flush()
    /// Starts each reference at 0 and lets it run to 1.
    func start() {
      let sprung = CASpringAnimation(keyPath: "position.x")
      (sprung.mass, sprung.stiffness, sprung.damping) = (1, 220, 24)
      sprung.duration = sprung.settlingDuration
      let eased = CABasicAnimation(keyPath: "position.x")
      eased.timingFunction = .init(name: .easeOut)
      let linear = CABasicAnimation(keyPath: "position.x")
      for (layer, clock) in [(spring, sprung), (ease, eased), (even, linear)] {
        if layer !== spring { clock.duration = 0.22 }
        (clock.fromValue, clock.toValue) = (0, 1)
        (clock.beginTime, clock.fillMode) = (root.timeOffset, .both)
        clock.isRemovedOnCompletion = false
        layer.add(clock, forKey: "reference")
      }
    }
    func share(_ layer: CALayer) -> CGFloat { layer.presentation()!.position.x }

    struct Shown {
      var height, angle, scale: CGFloat
      var centre: CGPoint
    }
    func shown(_ name: String) -> Shown {
      let layer = view(name).layer!
      let live = layer.presentation() ?? layer
      let matrix = live.affineTransform()
      let middle = CGPoint(x: live.bounds.width / 2, y: live.bounds.height / 2).applying(matrix)
      return Shown(
        height: live.bounds.height, angle: atan2(matrix.b, matrix.a) * 180 / .pi,
        scale: hypot(matrix.a, matrix.b),
        centre: CGPoint(x: live.position.x + middle.x, y: live.position.y + middle.y))
    }
    let restInstant = shown("instant")
    let restBottom = shown("bottom")
    let names = [
      "card", "panel", "drawer", "after", "mix", "below", "corner", "pinned", "hung", "held",
      "middle",
    ]
    let rest = Dictionary(uniqueKeysWithValues: names.map { ($0, shown($0)) })
    var wrong: [String] = []
    /// `parts` are the shares of the way that each clock has gone from the first pose.
    func check(_ when: String, spring s: CGFloat, ease e: CGFloat, scale: CGFloat, turn: CGFloat) {
      let below = 80 * e + 40 * e
      let expected: [String: (CGFloat, CGFloat, CGFloat, CGFloat, CGFloat)] = [
        "card": (80 * e, 6 * s, 1, 40 * s, 40 * e),
        "panel": (40 * e, 0, 1, 0, 80 * e + 20 * e),
        "drawer": (40 * e, 0, 1, 0, 20 * e),
        "after": (0, 0, 1, 0, 40 * e),
        "mix": (0, 90 * turn, 1 + 0.5 * scale, 0, below),
        "below": (0, 0, 1, 0, below),
        "corner": (40 * e, 0, 1.5, 0, 30 * e),
        // The scale has no transition, and its origin stays in place.
        "pinned": (40 * e, 0, 1.5, 0, 30 * e),
        "hung": (40 * e, 0, 1.5, 0, 10 * e),
        "held": (40 * e, 0, 1.5, 0, 30 * e),
        "middle": (40 * e, 0, 1.5, 0, 20 * e),
      ]
      let instant = shown("instant")
      let top = instant.centre.y - instant.height * instant.scale / 2
      if abs(top - restInstant.centre.y + 10) > 0.6
        || abs(instant.height - 20 - 40 * e) > 0.6
        || instant.scale != (view("instant").bounds.height == 60 ? 1.5 : 1)
      {
        wrong.append("\(when) instant scale moved the corner to \(top) at \(instant)")
      }
      let bottom = shown("bottom")
      let edge = bottom.centre.y + bottom.height * bottom.scale / 2
      if abs(edge - restBottom.centre.y + 5 - bottom.height) > 0.6
        || bottom.scale != 2.5 - instant.scale
      {
        wrong.append("\(when) bottom origin at \(edge) for \(bottom)")
      }
      for name in names {
        let (first, live, (height, angle, scale, x, y)) = (
          rest[name]!, shown(name), expected[name]!
        )
        let off = [
          live.height - first.height - height, live.angle - angle, (live.scale - scale) * 30,
          live.centre.x - first.centre.x - x, live.centre.y - first.centre.y - y,
        ]
        if off.contains(where: { abs($0) > 0.6 }) {
          wrong.append("\(when) \(name): \(off.map { ($0 * 100).rounded() / 100 })")
        }
      }
    }
    /// The top and the height of a layer on the screen.
    func span(_ layer: CALayer) -> (CGFloat, CGFloat) {
      let live = layer.presentation() ?? layer
      return (live.position.y - live.anchorPoint.y * live.bounds.height, live.bounds.height)
    }
    /// What a rounded box paints is on a layer inside its own, and its shadow stands beside it.
    func paint(_ name: String) -> [(CGFloat, CGFloat)] {
      let box = view(name) as! SceneBoxView
      return [box.fillLayer!].map(span)
        + appOuterShadowCarriers(host, box.nodeId).map { span($0.layer!) }
    }
    let boxes = ["panel", "drawer", "corner"]
    let painted = boxes.map(paint)
    precondition(painted.map(\.count) == [2, 1, 2], "a box has no shadow")
    func checkPaint(_ when: String, ease e: CGFloat) {
      // The panel moves down, and the corner draws at one and a half times its size.
      let moves = [[(0, 40), (80, 40)], [(0, 40)], [(0, 40), (0, 60)]]
      for (index, name) in boxes.enumerated() {
        for (part, now) in paint(name).enumerated() {
          let (before, (top, height)) = (painted[index][part], moves[index][part])
          if abs(now.0 - before.0 - CGFloat(top) * e) > 0.6
            || abs(now.1 - before.1 - CGFloat(height) * e) > 0.6
          {
            wrong.append("\(when) the paint \(part) of the \(name): \(before) is \(now)")
          }
        }
      }
    }
    /// The rows that a box fills when Core Animation draws its layer at `time`.
    func drawn(_ name: String, at time: Double) -> [Int] {
      let side = 200
      let descriptor = MTLTextureDescriptor.texture2DDescriptor(
        pixelFormat: .bgra8Unorm, width: side, height: side, mipmapped: false)
      descriptor.usage = [.renderTarget, .shaderRead]
      guard let texture = MTLCreateSystemDefaultDevice()?.makeTexture(descriptor: descriptor),
        let queue = texture.device.makeCommandQueue()
      else { fatalError("missing offscreen render target") }
      let renderer = CARenderer(mtlTexture: texture, options: [kCARendererMetalCommandQueue: queue])
      let (stage, box, source) = (CALayer(), CALayer(), view(name).layer!)
      stage.frame = CGRect(x: 0, y: 0, width: side, height: side)
      stage.backgroundColor = NSColor.black.cgColor
      (stage.speed, stage.timeOffset) = (0, time)
      (box.bounds, box.anchorPoint, box.transform) =
        (source.bounds, source.anchorPoint, source.transform)
      let top = rest[name]!.centre.y - 0.75 * rest[name]!.height
      box.position = CGPoint(x: 100, y: 50 + source.position.y - top)
      box.backgroundColor = NSColor.white.cgColor
      for key in source.animationKeys() ?? [] {
        box.add(source.animation(forKey: key)!.copy() as! CAAnimation, forKey: key)
      }
      stage.addSublayer(box)
      (renderer.layer, renderer.bounds) = (stage, stage.bounds)
      for _ in 0..<3 {
        CATransaction.flush()
        renderer.beginFrame(atTime: CACurrentMediaTime(), timeStamp: nil)
        renderer.addUpdate(stage.bounds)
        renderer.render()
        renderer.endFrame()
      }
      let fence = queue.makeCommandBuffer()!
      fence.commit()
      fence.waitUntilCompleted()
      var pixels = [UInt8](repeating: 0, count: side * side * 4)
      texture.getBytes(
        &pixels, bytesPerRow: side * 4, from: MTLRegionMake2D(0, 0, side, side), mipmapLevel: 0)
      let rows = (0..<side).filter { pixels[($0 * side + 101) * 4] > 127 }
      return rows.isEmpty ? [] : [rows[0], rows[rows.count - 1] + 1]
    }
    /// Half as large again, a box 20 high fills 30 rows from row 50. As it grows by 40, its top goes
    /// up by half the way that the origin goes down.
    func checkDrawn(_ when: String, ease e: CGFloat) {
      for (name, origin) in [("pinned", 0), ("hung", 40), ("held", 0), ("middle", 20)] {
        let top = 50 - CGFloat(origin) * e / 2
        let want = [top, top + 30 + 60 * e]
        let rows = drawn(name, at: root.timeOffset)
        if rows.count != 2 || zip(rows, want).contains(where: { abs(CGFloat($0) - $1) > 1 }) {
          wrong.append("\(when) \(name) is drawn on rows \(rows), not \(want)")
        }
      }
    }
    func press(_ height: CGFloat) {
      _ = view("go").accessibilityPerformPress()
      until("a height of \(height)") { view("card").bounds.height == height }
      start()
      CATransaction.flush()
    }
    func at(_ time: Double) {
      root.timeOffset = time
      CATransaction.flush()
    }

    press(180)
    check("first frame", spring: 0, ease: 0, scale: 0, turn: 0)
    for time in [0.04, 0.09, 0.15] {
      at(100 + time)
      check(
        "after \(time)", spring: share(spring), ease: share(ease), scale: share(even),
        turn: min(1, share(even) * 2))
      checkPaint("after \(time)", ease: share(ease))
      checkDrawn("after \(time)", ease: share(ease))
    }
    // A press on the way back starts from what is on the screen.
    let (s, e, t) = (share(spring), share(ease), share(even))
    press(100)
    check("turned back", spring: s, ease: e, scale: t, turn: 1)
    at(100.2)
    check(
      "on the way back", spring: s * (1 - share(spring)), ease: e * (1 - share(ease)),
      scale: t * (1 - share(even)), turn: 1 - share(even) * 2)
    checkPaint("on the way back", ease: e * (1 - share(ease)))
    checkDrawn("on the way back", ease: e * (1 - share(ease)))
    at(103)
    check("at rest", spring: 0, ease: 0, scale: 0, turn: 0)

    // Scale one needs no position track. Reverse halfway through the height track.
    press(180)
    at(root.timeOffset + 0.11)
    let halfway = shown("bottom")
    press(100)
    let reversed = shown("bottom")
    if halfway.scale != 1 || reversed.scale != 1.5 || abs(halfway.height - reversed.height) > 0.6
      || abs(halfway.centre.y + halfway.height / 2 - reversed.centre.y - reversed.height * 0.75)
        > 0.6
    {
      wrong.append("reversing at \(halfway) jumped to \(reversed)")
    }
    at(root.timeOffset + 3)

    // A drawer that grows alone carries what stands below its parent.
    let closed = ["panel", "below"].map(shown)
    _ = view("open").accessibilityPerformPress()
    until("the open drawer") { view("drawer").bounds.height == 50 }
    start()
    at(root.timeOffset + 0.09)
    let grown = shown("panel").height - closed[0].height - 30 * share(ease)
    let moved = shown("below").centre.y - closed[1].centre.y - 30 * share(ease)
    if abs(grown) > 0.6 || abs(moved) > 0.6 { wrong.append("the open drawer: \(grown) \(moved)") }
    // A turn that starts during a slide lets the slide go on.
    let late = view("late").layer!
    let still = shown("late")
    let time = root.timeOffset
    _ = view("slide").accessibilityPerformPress()
    until("the slide") { late.animation(forKey: "exact.transform.translation.x") != nil }
    start()
    at(time + 0.05)
    let gone = share(even)
    _ = view("turn").accessibilityPerformPress()
    until("the turn") { late.animation(forKey: "exact.rotate") != nil }
    at(time + 0.1)
    let slid = shown("late").centre.x - still.centre.x - 60 * share(ease)
    let turned = shown("late").angle - 90 * (share(even) - gone)
    if abs(slid) > 0.6 || abs(turned) > 0.6 { wrong.append("the late turn: \(slid) \(turned)") }
    /// The clocks of a size on the layers that paint a box.
    func clocks(_ name: String) -> [String] {
      let box = view(name) as! SceneBoxView
      let layers =
        [box.layer, box.fillLayer] + appOuterShadowCarriers(host, box.nodeId).map(\.layer)
      return layers.flatMap { $0?.animationKeys() ?? [] }.filter { $0.hasPrefix("exact.layout.") }
    }
    // A box that is put to rest on the way leaves no clock on what paints it.
    press(180)
    precondition(clocks("corner").count > 3 && clocks("panel").count > 3)
    at(root.timeOffset + 0.11)
    _ = view("still").accessibilityPerformPress()
    until("the corner at rest") { clocks("corner").isEmpty }
    for step in [0.0, 0.05] {
      at(root.timeOffset + step)
      let bottom = shown("bottom")
      if bottom.scale != 2 || bottom.height >= 60
        || abs(bottom.centre.y - restBottom.centre.y + 5) > 0.6
      {
        wrong.append("scale changed during growth at \(bottom)")
      }
    }
    MacTransitions.reset(view("drawer"))
    if !clocks("drawer").isEmpty { wrong.append("the drawer keeps \(clocks("drawer"))") }
    // At half time the departing red box spans x = 40...100. Its parent ends at 80.
    let parents = ["pair", "alone"].map { view($0).layer! }
    _ = view("drop").accessibilityPerformPress()
    until("both departing boxes") {
      parents.allSatisfy { $0.sublayers?.contains { $0.name == "exact.exit" } == true }
    }
    CATransaction.flush()
    at(root.timeOffset + 0.5)
    for parent in parents {
      let context = macBitmapContext(120, 40)!
      context.clear(CGRect(x: 0, y: 0, width: 120, height: 40))
      parent.presentation()!.render(in: context)
      let bytes = context.data!.assumingMemoryBound(to: UInt8.self)
      func painted(_ x: Int, _ y: Int) -> Bool {
        bytes[context.bytesPerRow * y + x * 4 + 3] > 127
      }
      if !painted(60, 20) || painted(30, 20) || painted(90, 20) || painted(78, 1) {
        wrong.append("a departing child missed the rounded clip on \(parent)")
      }
    }
    if !wrong.isEmpty { fatalError(wrong.joined(separator: "\n")) }
    window.orderOut(nil)
  }
}
