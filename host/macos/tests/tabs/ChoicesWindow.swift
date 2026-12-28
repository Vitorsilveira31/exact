@discardableResult @MainActor private func spin(
  _ time: TimeInterval = 0.8, until done: () -> Bool = { false }
) -> Bool {
  let end = Date().addingTimeInterval(time)
  while Date() < end {
    if done() { return true }
    _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
  }
  return false
}

/// Waits for the engine, which answers from its worker. A release build stops without a
/// word, so the report names the check.
@MainActor private func expect(
  _ holds: @autoclosure () -> Bool, _ what: @autoclosure () -> String = "", line: Int = #line
) {
  func report(_ text: String) {
    try! "line \(line) \(text)".write(toFile: "report.json", atomically: true, encoding: .utf8)
  }
  report("")
  if !spin(5, until: holds) {
    report(what())
    preconditionFailure()
  }
}

#if canImport(AppKit, _version: 2700)
  @available(macOS 27, *)
  @MainActor private func checkRefresh(
    _ rows: SceneScrollView, _ reloads: () -> String, _ press: (String) -> Void
  ) {
    let clip = rows.contentView
    expect(rows.refreshController != nil, "missing refresh controller")
    let control = rows.refreshController!
    func wheel(_ phase: CGScrollPhase, _ y: Int32 = 0) {
      let raw = CGEvent(
        scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2, wheel1: y, wheel2: 0, wheel3: 0)!
      raw.setIntegerValueField(.scrollWheelEventScrollPhase, value: Int64(phase.rawValue))
      rows.scrollWheel(with: NSEvent(cgEvent: raw)!)
    }
    func pull(_ steps: Int, _ distance: Int32) {
      wheel(.began, distance)
      for _ in 0..<steps {
        wheel(.changed, distance)
        spin(0.016)
      }
    }
    func state(_ count: Int, refreshing: Bool, _ what: String) {
      expect(
        reloads() == "reloads \(count)" && control.isRefreshing == refreshing,
        "\(what): \(reloads()), refreshing \(control.isRefreshing), \(clip.bounds)")
    }
    pull(3, 10)
    wheel(.ended)
    spin()
    state(0, refreshing: false, "a short pull")
    expect(clip.bounds.minY == 0)
    pull(40, 30)
    state(1, refreshing: true, "a pull")
    wheel(.changed, 30)
    wheel(.ended)
    spin()
    state(1, refreshing: true, "a released pull")
    expect(clip.bounds.minY < 0 && clip.scrollPosition.y == 0)
    press("Finish")
    spin()
    state(1, refreshing: false, "a finished reload")
    expect(clip.bounds.minY == 0, "a finished reload left the rows at \(clip.bounds.minY)")
    press("Hush")
    spin()
    pull(40, 30)
    wheel(.ended)
    spin()
    state(2, refreshing: false, "an action that never set refreshing")
    let page = rows.superview!
    let ways: [(String, () -> Void, () -> Void)] = [
      ("hides", { rows.isHidden = true }, { rows.isHidden = false }),
      ("leaves its window", { rows.removeFromSuperview() }, { page.addSubview(rows) }),
    ]
    for (count, (way, leave, back)) in zip(3..., ways) {
      pull(40, 30)
      state(count, refreshing: true, "a pull in a list that \(way)")
      leave()
      state(count, refreshing: false, "a list that \(way)")
      back()
      wheel(.ended)
      spin()
      state(count, refreshing: false, "a list that came back")
    }
    press("Start")
    state(4, refreshing: true, "a refresh that the app started")
    expect(clip.bounds.minY < 0, "the indicator stayed above the rows")
    clip.scrollToPosition(CGPoint(x: 0, y: 300))
    rows.reflectScrolledClipView(clip)
    spin(0.3)
    let reading = clip.bounds.minY
    press("Finish")
    spin()
    expect(
      clip.bounds.minY == reading,
      "the end of a refresh moved the rows from \(reading) to \(clip.bounds.minY)")
    press("Start")
    expect(control.isRefreshing)
    spin()
    expect(clip.bounds.minY == reading, "the start of a refresh moved the rows")
    press("Leave")
    expect(rows.window == nil)
    rows.resetForRecycle(oldId: rows.nodeId, newId: 0, host: nil)
    expect(rows.refreshController == nil && !control.isRefreshing && clip.contentInsets.top == 0)
    expect(reloads() == "reloads 4")
  }
#endif

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    // AppKit's concurrent tracking reads the trackpad and ignores the events of a test.
    let responsive = class_getClassMethod(
      SceneScrollView.self, #selector(getter: NSView.isCompatibleWithResponsiveScrolling))!
    let never: @convention(block) (AnyObject) -> Bool = { _ in false }
    method_setImplementation(responsive, imp_implementationWithBlock(never))
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    expect(host.snapshot != nil, "no scene")
    var scene: Snapshot { host.snapshot! }
    func press(_ name: String) {
      expect(scene.order.contains { scene.name($0) == name }, name)
      let id = scene.order.first { scene.name($0) == name && host.views[$0] is SceneControlView }!
      let pressed = host.performAccessiblePress(id)
      expect(pressed, name)
    }
    let group = scene.order.first { scene.role($0) == .radiogroup }!
    let ids = scene.children(group)
    func choose(_ segment: Int, in strip: NSSegmentedControl) {
      strip.selectedSegment = segment
      let sent = strip.sendAction(strip.action, to: strip.target)
      expect(sent)
    }
    var strip: NSSegmentedControl? {
      host.views[group]!.subviews.compactMap { $0 as? NSSegmentedControl }.first
    }
    func names() -> [String?] {
      let items = strip?.cell?.accessibilityChildren() as? [NSAccessibilityProtocol]
      return items?.map { $0.accessibilityLabel() } ?? []
    }
    expect(strip?.segmentCount == 2, "symbols fell back to single buttons")
    let first = strip!
    func images() -> [NSImage?] { (0..<2).map { first.image(forSegment: $0) } }
    let bullets = images()
    expect(bullets.allSatisfy { $0 != nil && $0!.size.width > 0 })
    expect(names() == ["List", "Grid"] && first.selectedSegment == 0)
    expect(ids.allSatisfy { host.views[$0]!.isHidden })
    host.rebuildKeyViewLoopIfNeeded()
    expect(host.nextKeyView === first && first.nextKeyView === find("until"))
    _ = try! host.captureSnapshotPNG(to: URL(fileURLWithPath: "choices.png"))

    spin()
    let widths = ids.map { host.views[$0]!.frame.width }
    expect(widths.allSatisfy { $0 > 30 }, "a chosen symbol has no room around it: \(widths)")
    choose(1, in: first)
    expect(first.selectedSegment == 1)
    expect(scene.order.contains { scene.text($0) == "grid 1" })
    spin()
    let chosen = ids.map { host.views[$0]!.frame.width }
    expect(chosen == widths, "a choice moved the segments from \(widths) to \(chosen)")
    press("Rename")
    expect(strip === first && scene.children(group) == ids)
    expect(names() == ["Rows", "Grid"], "\(names())")
    expect(images()[0] !== bullets[0] && images()[0] != nil)
    press("Word")
    expect(strip === first && images()[0] == nil && images()[1] != nil)
    expect(first.label(forSegment: 0) == "Rows" && names() == ["Rows", "Grid"])
    press("Word")
    expect(images()[0] != nil && first.label(forSegment: 0) == "")
    press("Rename")
    choose(0, in: first)
    press("Lock")
    expect(!first.isEnabled(forSegment: 1) && first.isEnabled(forSegment: 0))
    choose(1, in: first)
    spin()
    expect(first.selectedSegment == 0)
    expect(scene.order.contains { scene.text($0) == "list 2" })
    press("Lose")
    expect(strip == nil && ids.allSatisfy { !host.views[$0]!.isHidden })
    press("Lose")
    expect(strip != nil && names() == ["List", "Grid"])
    let flags = scene.order.last { scene.role($0) == .radiogroup }!
    let flagged = scene.children(flags).compactMap { host.views[$0] as? SceneControlView }
    expect(flagged.count == 2 && flagged.allSatisfy { $0.symbol != nil && !$0.isHidden })
    expect(!host.views[flags]!.subviews.contains { $0 is NSSegmentedControl })
    for (name, segments) in [("Speed", 0), ("Range", 2), ("Own range", 0)] {
      let id = scene.order.first { scene.name($0) == name }!
      let strips = host.views[id]!.subviews.compactMap { $0 as? NSSegmentedControl }
      expect((strips.first?.segmentCount ?? 0) == segments, "\(name): \(strips)")
      let shown = scene.children(id).filter { !host.views[$0]!.isHidden }
      expect(shown.count == 2 - segments, "\(name) shows \(shown.count) buttons")
    }

    func find(_ testId: String) -> NSView {
      host.views[host.testIds.first { $0.value == testId }!.key]!
    }
    expect(find("until") is MacDayButton, "an empty date shows a day")
    let empty = find("until") as! MacDayButton
    expect(empty.image != nil && empty.title.isEmpty)
    // The row above takes the measured size of its symbols a moment later.
    spin()
    let place = empty.frame
    expect(empty.cell?.accessibilityLabel() == "Read by")
    window.becomeKey()
    expect(host.isWindowKey)
    let focused = window.makeFirstResponder(empty)
    expect(focused)
    press("Set")
    expect(find("until") is MacDatePicker, "missing date field")
    let dated = find("until") as! MacDatePicker
    expect(
      empty.superview == nil && dated.frame == place && dated.stringValue.contains("26"),
      "\(empty.superview as Any) \(dated.frame) \(place) \(dated.stringValue)")
    expect(window.firstResponder === dated, "the focus went to \(window.firstResponder as Any)")
    _ = try! host.captureSnapshotPNG(to: URL(fileURLWithPath: "dated.png"))
    press("Clear")
    expect(dated.superview == nil)
    expect(
      window.firstResponder === find("until") && find("until") is MacDayButton,
      "the focus went to \(window.firstResponder as Any)")
    #if canImport(AppKit, _version: 2700)
      if #available(macOS 27, *) {
        checkRefresh(
          find("rows") as! SceneScrollView,
          { scene.order.map { scene.text($0) }.first { $0.hasPrefix("reloads") }! }, press)
      }
    #endif
  }
}
