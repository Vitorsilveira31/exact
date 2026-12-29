extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func spin(_ seconds: Double) { RunLoop.main.run(until: Date().addingTimeInterval(seconds)) }
    func press(_ name: String) {
      guard let id = find(name), host.performAccessiblePress(id) else {
        fatalError("press \(name)")
      }
    }
    func layers(_ name: String) -> [CALayer] {
      let layer = host.views[find(name)!]!.layer!
      return [layer] + (layer.sublayers ?? [])
    }
    func tracks(_ name: String) -> [String] {
      if name == "gone" {
        return layers("parent").compactMap { $0.name == "exact.exit" ? "ghost" : nil }
      }
      return layers(name).flatMap { $0.animationKeys() ?? [] }
        .filter { $0.hasPrefix("exact") && !$0.contains(".fill") }
    }
    // Core Animation discards the tracks of a window that is not on the screen.
    window.orderFrontRegardless()
    spin(0.5)
    func until(_ message: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(4)
      while !ready() {
        if Date() >= limit { fatalError(message) }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func run(
      _ name: String, atLeast seconds: Double, older: String? = nil, _ during: () -> Void = {}
    ) {
      let before = text("log")
      let start = Date()
      press("go-\(name)")
      spin(0.15)
      let played = tracks(name)
      if played.isEmpty { fatalError("\(name) played nothing") }
      during()
      until("\(name) had no answer for \(played)") { text("log") != before }
      let took = Date().timeIntervalSince(start)
      let left = tracks(name)
      let ended = older.map { left.contains($0) } ?? left.isEmpty
      if took < seconds || !ended || text("log") != before + name {
        fatalError("\(name) answered \(text("log")) after \(took) with \(left) left")
      }
    }
    for name in ["scale", "turn", "steps", "fill", "round", "edge"] { run(name, atLeast: 0.3) }
    // The keyframes start again at the new width and keep their clock.
    run("swing", atLeast: 0.6) { press("widen") }
    run("spin", atLeast: 0.6) { press("resize") }
    run("repaint", atLeast: 0.6) { press("widen") }
    run("gone", atLeast: 0.6)
    // Neither the fill nor the turn that started with prime belongs to the next update.
    press("prime")
    run("fresh", atLeast: 0.3, older: "exact.backgroundColor")
    press("pause")
    run("resume", atLeast: 0.3)
    run("partial", atLeast: 0.3, older: "exact.rotate")
    // The system discards the playback after an update that leaves the card alone.
    run("fade", atLeast: 0.15) {
      press("tick")
      until("tick did not publish") { text("count") == "1" }
      for layer in layers("fade") { layer.removeAllAnimations() }
    }
  }
}
