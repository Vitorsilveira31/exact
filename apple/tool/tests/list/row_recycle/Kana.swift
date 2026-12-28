import UIKit

private enum KanaProbe {
  static let token = NSObject()
  static let refusal = NSObject()
}

/// Refuses one revision after the host has read where its rows stand.
@MainActor func kanaRefuses(_ host: SessionView) -> Bool {
  let key = Unmanaged.passUnretained(KanaProbe.refusal).toOpaque()
  defer { objc_setAssociatedObject(host, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC) }
  return objc_getAssociatedObject(host, key) != nil
}

@MainActor func attachRowRecycleChecks(_ host: SessionView) {
  let key = Unmanaged.passUnretained(KanaProbe.token).toOpaque()
  guard objc_getAssociatedObject(host, key) == nil else { return }
  objc_setAssociatedObject(host, key, true, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  Task { @MainActor in
    func text(_ name: String) -> UInt32? {
      host.views.keys.first { host.snapshot?.text($0) == name }
    }
    func row(_ name: String) -> UIView {
      host.views[UInt32(host.snapshot!.parent(text(name)!))]!
    }
    func pause(_ milliseconds: Int) async {
      try? await Task.sleep(for: .milliseconds(milliseconds))
    }
    while text("w-42") == nil { await pause(10) }
    let (word, next) = (row("w-42"), row("word-0"))
    var port = word
    while !(port is UIScrollView) { port = port.superview! }
    let list = port as! UIScrollView
    while word.layer.presentation() == nil { await pause(10) }

    /// Where the model and the screen show a row, below the top of the list.
    func model(_ view: UIView) -> CGFloat {
      view.convert(view.bounds, to: list).minY - list.contentOffset.y
    }
    func shown(_ view: UIView) -> CGFloat {
      CATransaction.flush()
      guard let live = view.layer.presentation(), let port = list.layer.presentation() else {
        return model(view)
      }
      return live.convert(live.bounds, to: port).minY - port.bounds.minY
    }
    func press(_ name: String) {
      let button = host.views.values.lazy.compactMap { $0 as? UIButton }
        .first { $0.accessibilityIdentifier == name }!
      button.sendActions(for: .touchUpInside)
    }
    func until(_ ready: () -> Bool) async {
      let deadline = CACurrentMediaTime() + 3
      while !ready() && CACurrentMediaTime() < deadline { await pause(4) }
    }
    func report(_ result: [String: Any]) throws {
      let url = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      try JSONSerialization.data(withJSONObject: result).write(
        to: url.appendingPathComponent("recycle.json"), options: .atomic)
    }
    if CommandLine.arguments.contains("height")
      || CommandLine.arguments.contains("discard-placement")
    {
      var result: [String: Any] = [:]
      func tap(_ id: UInt32) {
        let scene = host.snapshot!
        host.dispatchPress(id, generation: scene.node(id)!.generation, snapshot: scene)
      }
      guard let grow = host.views.keys.first(where: { host.testIdentifier($0) == "grow" }),
        let shift = host.views.keys.first(where: { host.testIdentifier($0) == "shift" })
      else {
        try! report(["mounted": host.views.keys.compactMap { host.testIdentifier($0) }])
        return
      }
      let growing = host.views[grow]!.layer
      let follower = host.views[shift]!.layer
      tap(grow)
      await until { growing.bounds.height == 100 }
      CATransaction.flush()
      let shownBox = growing.presentation()!.frame
      result["height"] = shownBox.height
      result["gap"] = follower.presentation()!.frame.minY - shownBox.maxY
      let end = follower.position.y
      tap(shift)
      await until { follower.position.y > end }
      CATransaction.flush()
      result["independent"] = abs(follower.presentation()!.position.y - end - 20) < 0.5

      let key = "exact.follow.position.y"
      let paint = CALayer()
      let track = CABasicAnimation(keyPath: "position.y")
      track.duration = 60
      paint.add(track, forKey: key)
      host.poolRemovedLayer(paint)
      result["pool"] = host.takePooledLayer() === paint && paint.animation(forKey: key) == nil
      paint.add(track, forKey: key)
      host.layers[UInt32.max] = paint
      let detached = host.detachRecycledViews([(UInt32.max, UInt32.max - 1)])
      result["pair"] = detached.first?.layer === paint && paint.animation(forKey: key) == nil
      try! report(result)
      return
    }
    func still(_ names: [String]) -> Bool {
      names.allSatisfy { abs(shown(row($0)) - model(row($0))) < 0.01 }
    }
    /// Watch for longer than the transition. `passes` counts the frames strictly between two places.
    /// One read right after a commit can mix the old and new places, so only two in a row count
    /// against `steady`.
    func watch(_ view: UIView, _ start: CGFloat, _ end: CGFloat, still names: [String]) async
      -> [String: Any]
    {
      var (passes, lapses, steady) = (0, 0, true)
      let deadline = CACurrentMediaTime() + 0.8
      let (low, high) = (min(start, end), max(start, end))
      while CACurrentMediaTime() < deadline {
        await pause(8)
        let y = shown(view)
        if y > low + 1 && y < high - 1 { passes += 1 }
        lapses = y > low - 1 && y < high + 1 && still(names) ? 0 : lapses + 1
        steady = steady && lapses < 2
      }
      return [
        "slides": passes > 2, "steady": steady, "end": shown(view), "model": model(view),
      ]
    }
    var result: [String: Any] = [
      "start": model(word), "mounted": word.superview?.superview === list,
    ]

    press("move")
    await until { model(word) == 200 }
    result["move"] = await watch(word, 40, 200, still: ["word-0", "word-1"])
    press("move")
    await until { model(word) == 40 }
    await pause(800)

    // This update turns transitions off.
    press("jump")
    await until { model(word) == 200 }
    result["jump"] = await watch(word, 200, 200, still: ["さ", "sa", "word-0"])
    press("jump")
    await until { model(word) == 40 }

    // word-0 stands just below the visible part and trades places with a visible word.
    press("swap")
    await until { model(next) == 40 }
    result["enter"] = await watch(next, 280, 40, still: ["word-1"])
    press("swap")
    await until { model(next) == 280 }
    await pause(800)

    // A height above the words changes while they slide.
    press("swap")
    await until { model(next) == 40 }
    await pause(150)
    press("correct")
    await until { model(next) > 41 }
    result["correctedSlide"] = await watch(next, 301, 60, still: ["word-1"])
    press("correct")
    await until { model(next) == 40 }
    result["correction"] = await watch(next, 40, 40, still: ["さ", "sa", "た", "w-42", "word-1"])
    press("swap")
    await until { model(next) == 280 }
    await pause(800)

    // The host refuses the revision that trades the words. Core sends them again.
    let refusal = Unmanaged.passUnretained(KanaProbe.refusal).toOpaque()
    objc_setAssociatedObject(host, refusal, true, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    press("swap")
    await until { model(next) == 40 }
    result["refused"] = objc_getAssociatedObject(host, refusal) == nil
    await pause(800)
    press("correct")
    await until { model(next) > 41 }
    result["afterRefusal"] = await watch(next, 60, 60, still: ["さ", "た", "w-42", "word-1"])
    press("correct")
    press("swap")
    await until { model(next) == 280 }
    await pause(800)

    list.setContentOffset(CGPoint(x: 0, y: 1200), animated: false)
    await until { text("word-28") != nil }
    result["scroll"] = still(["word-26", "word-27", "word-28"])
    list.setContentOffset(CGPoint(x: 0, y: 129), animated: false)
    await until { text("sa") != nil && text("w-42") != nil }
    await pause(300)
    result["scrollBack"] = still(["sa", "shi", "word-0"])
    let anchor = row("sa")
    result["clip"] = model(anchor)
    press("move")
    await until { list.contentOffset.y != 129 }
    result["anchor"] = await watch(anchor, -9, -9, still: ["sa", "shi", "su"])

    result["selected"] = text("Selected w-42") != nil
    try! report(result)
  }
}
