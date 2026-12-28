import Metal
import QuartzCore

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    func id(_ name: String) -> UInt32? {
      host.testIds.first { $0.value == name }?.key
    }
    func view(_ name: String) -> NSView? { id(name).flatMap { host.views[$0] } }
    func wait(_ name: @autoclosure () -> String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(5)
      while true {
        window.layoutIfNeeded()
        if ready() { return }
        if Date() > deadline { fatalError("waiting for " + name()) }
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
    }
    wait("words") { view("w-42") != nil }
    let list = view("words") as! SceneScrollView
    let word = view("w-42")!
    func top(_ row: NSView) -> CGFloat { row.convert(row.bounds, to: list.flippedDoc).minY }
    guard top(word) == 40 else { fatalError("word started at \(top(word))") }
    // The background window has no screen compositor. Attach the real
    // AppKit layer tree to an offscreen Core Animation destination.
    var root = word.layer!
    while let parent = root.superlayer { root = parent }
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: Int(root.bounds.width), height: Int(root.bounds.height),
      mipmapped: false)
    descriptor.usage = [.renderTarget, .shaderRead, .shaderWrite]
    guard let texture = MTLCreateSystemDefaultDevice()?.makeTexture(descriptor: descriptor) else {
      fatalError("missing offscreen render target")
    }
    let queue = texture.device.makeCommandQueue()!
    let renderer = CARenderer(
      mtlTexture: texture, options: [kCARendererMetalCommandQueue: queue])
    renderer.layer = root
    renderer.bounds = root.bounds
    // Advance the layer tree explicitly so a busy worker cannot run out
    // the transition before we sample it.
    let speed = root.speed
    let offset = root.timeOffset
    root.speed = 0
    root.timeOffset = 1
    defer {
      renderer.layer = nil
      root.timeOffset = offset
      root.speed = speed
    }
    func present() {
      CATransaction.flush()
      renderer.beginFrame(atTime: CACurrentMediaTime(), timeStamp: nil)
      renderer.addUpdate(renderer.bounds)
      renderer.render()
      renderer.endFrame()
    }
    present()
    let reduced = NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
    func shown(_ name: String) -> CGFloat {
      let row = view(name)!
      return top(row) + (row.layer!.presentation() ?? row.layer!).position.y
        - row.layer!.position.y
    }
    func press(_ name: String) { precondition(host.performAccessiblePress(id(name)!)) }
    func advance(_ time: Double) {
      root.timeOffset += time
      present()
    }
    func moves(_ name: String, from start: CGFloat, to end: CGFloat) {
      let y = shown(name)
      guard reduced ? y == end : y > min(start, end) + 1 && y < max(start, end) - 1 else {
        fatalError("\(name) presented at \(y) between \(start) and \(end)")
      }
    }
    func rests(_ names: String...) {
      for name in names where shown(name) != top(view(name)!) {
        fatalError("\(name) slides at \(shown(name)) to \(top(view(name)!))")
      }
    }
    press("move")
    wait("new position") { top(word) == 200 }
    guard view("w-42") === word else { fatalError("word replaced") }
    advance(0.15)
    moves("w-42", from: 40, to: 200)
    advance(1)
    press("move")
    wait("original order") { top(word) == 40 }
    advance(1)

    // This update turns transitions off.
    press("jump")
    wait("order after the jump") { top(word) == 200 }
    present()
    rests("w-42", "さ", "sa", "word-0")
    press("jump")
    wait("order before the jump") { top(word) == 40 }
    present()
    rests("w-42", "さ", "sa", "word-0")

    // word-0 stands just below the visible part and trades places with a visible word.
    guard let entering = view("word-0"), top(entering) == 280 else { fatalError("no next word") }
    press("swap")
    wait("swapped words") { top(word) == 280 && top(entering) == 40 }
    guard view("word-0") === entering else { fatalError("entering word replaced") }
    advance(0.15)
    moves("word-0", from: 280, to: 40)
    moves("w-42", from: 40, to: 280)
    rests("word-1", "word-2")

    // A height above the words changes while they slide. They take the same way to the new places.
    let before = shown("word-0")
    press("correct")
    wait("corrected heights") { top(entering) != 40 }
    present()
    let correction = top(entering) - 40
    guard reduced || abs(shown("word-0") - before - correction) < 1 else {
      fatalError("the correction moved word-0 from \(before) to \(shown("word-0"))")
    }
    rests("word-1", "word-2")
    advance(1)
    for name in ["word-0", "w-42"] where shown(name) != top(view(name)!) {
      fatalError("\(name) ended at \(shown(name)), not \(top(view(name)!))")
    }
    press("correct")
    wait("first heights") { top(entering) == 40 }
    present()
    rests("word-0", "さ", "sa", "た", "w-42", "word-1")
    press("swap")
    wait("first order") { top(word) == 40 }
    advance(1)

    let words = id("words")!
    guard scriptAppScroll(host, words, 129), scriptAppScrollSettle(host, words) else {
      fatalError("could not scroll the list")
    }
    host.flushMacScrollReports()
    func clipped() -> Bool { top(view("sa")!) - list.contentView.bounds.minY == -9 }
    wait("clipped first word") { clipped() }
    present()
    rests("sa", "shi", "word-1")
    press("move")
    wait("restored clip at \(list.contentView.bounds.minY), sa at \(top(view("sa")!))") {
      top(view("sa")!) == 40 && clipped()
    }
    advance(0.15)
    rests("sa", "shi", "su")
    // The word started 89 points above the visible part, which itself moved by 80.
    moves("w-42", from: -40, to: 200)
    let detail = id("detail").flatMap { host.snapshot?.text($0) }
    guard detail == "Selected w-42" else {
      fatalError("lost selection \(String(describing: detail))")
    }
  }
}
