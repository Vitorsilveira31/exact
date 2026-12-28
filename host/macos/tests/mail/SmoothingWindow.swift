extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    window.setContentSize(NSSize(width: 700, height: 640))
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    // A release build prints no message for a failed precondition.
    func need(_ holds: Bool, _ message: String) {
      if !holds { fatalError(message) }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError(label) }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func set(_ field: String, _ value: String) {
      need(host.deliverFieldText(nodeId: find(field)!, value: value), field)
      until("\(field) \(value)") { host.snapshot?.text(find(field)!) == value }
      if field == "smooth" {
        until("mount") { (find("mounted") != nil) == (value == "antialiased") }
      }
      window.displayIfNeeded()
    }
    // The coverage of the text alone. Every view here draws on nothing.
    func ink(_ view: NSView) -> Double {
      let shot = NSBitmapImageRep(
        bitmapDataPlanes: nil, pixelsWide: Int(view.bounds.width) * 2,
        pixelsHigh: Int(view.bounds.height) * 2, bitsPerSample: 8, samplesPerPixel: 4,
        hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0,
        bitsPerPixel: 0)!
      shot.size = view.bounds.size
      view.cacheDisplay(in: view.bounds, to: shot)
      var sum = 0
      for y in 0..<shot.pixelsHigh {
        for x in 0..<shot.pixelsWide {
          sum += Int(shot.bitmapData![y * shot.bytesPerRow + x * 4 + 3])
        }
      }
      return Double(sum) / 255
    }
    until("fields") { find("page-plain") != nil && find("row0") != nil }
    window.displayIfNeeded()

    let kinds = [
      "plain", "cut", "selectable", "value", "hint", "secret", "copies", "note", "reply",
    ]
    func measure(_ names: [String]) -> [String: Double] {
      Dictionary(uniqueKeysWithValues: names.map { ($0, ink(view($0)!)) })
    }
    // Smoothing adds 7 to 33 percent of ink here. Two drawings of the same text agree.
    func thinner(_ name: String, _ thin: Double, _ full: Double) {
      need(full > 500 && thin < full * 0.95, "\(name): \(thin) against \(full)")
    }
    func same(_ name: String, _ one: Double, _ other: Double) {
      need(abs(one - other) < 1, "\(name): \(one) and \(other)")
    }
    let page = kinds.map { "page-\($0)" } + ["row0"]
    let reset = kinds.map { "reset-\($0)" }
    for scheme in ["light", "dark"] {
      set("scheme", scheme)
      set("smooth", "auto")
      let auto = measure(page + reset)
      set("smooth", "antialiased")
      let thin = measure(page + reset)
      let dark = view("page")!.effectiveAppearance.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua
      need(dark == (scheme == "dark"), "\(scheme) on the box that sets both")
      for name in page { thinner("\(scheme) \(name)", thin[name]!, auto[name]!) }
      for name in reset { same("\(scheme) \(name)", thin[name]!, auto[name]!) }
      same("\(scheme) mounted", ink(view("mounted")!), thin["page-plain"]!)
      set("smooth", "auto")
      for (name, full) in measure(page) { same("\(scheme) \(name) again", full, auto[name]!) }
    }

    // The rows past 19 keep the system's drawing. They reuse the views of the first rows.
    let full = ink(view("row0")!)
    set("smooth", "antialiased")
    let thin = ink(view("row0")!)
    let list = view("row0")!.enclosingScrollView as! SceneScrollView
    let reused = host.recycledViewCount
    for (row, expected) in [("row39", full), ("row0", thin)] {
      let end = row == "row0" ? 0 : list.mainAxis().maximum
      need(scriptAppScroll(host, list.nodeId, end), "scroll to \(row)")
      need(scriptAppScrollSettle(host, list.nodeId), "settle at \(row)")
      until(row) { find(row) != nil }
      window.displayIfNeeded()
      same("reused \(row)", ink(view(row)!), expected)
    }
    need(host.recycledViewCount > reused, "no row was reused")
    // A drawn row can keep its image for a row that differs only in its strokes.
    let row = view("row0") as! SceneTextView
    row.updateLayer()
    row.resetForRecycle(live: true)
    need(row.layer?.contents != nil, "the row lost its image")
    let next = find("reset-plain")!
    let other = host.views.updateValue(row, forKey: next)
    host.refreshAppearances(in: [next])
    host.views[next] = other
    same("a kept image", ink(row), full)

    // The fields of a window share one editor, which follows the field that it edits.
    func edit(_ name: String) -> Double {
      let field = view(name) as! NSTextField
      need(window.makeFirstResponder(field), "\(name) takes no focus")
      let editor = field.currentEditor() as! NSTextView
      editor.setSelectedRange(NSRange(location: 0, length: 0))
      editor.insertionPointColor = .clear
      window.displayIfNeeded()
      return ink(editor)
    }
    let edited = edit("page-value")
    thinner("editor", edited, edit("reset-value"))
    same("editor again", edit("page-value"), edited)
  }
}
