extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker
    else { fatalError("missing window or wrong owner") }
    window.setContentSize(NSSize(width: 700, height: 640))
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView { host.views[find(name)!]! }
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
    func set(_ value: String) {
      need(host.deliverFieldText(nodeId: find("mode")!, value: value), value)
      until(value) { host.snapshot?.text(find("mode")!) == value }
      RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.2))
      window.displayIfNeeded()
    }
    func ink(_ name: String) -> Double {
      let view = view(name)
      let shot = NSBitmapImageRep(
        bitmapDataPlanes: nil, pixelsWide: Int(view.bounds.width.rounded(.up)) * 2,
        pixelsHigh: Int(view.bounds.height.rounded(.up)) * 2, bitsPerSample: 8, samplesPerPixel: 4,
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
    func near(_ one: Double, _ other: Double, _ within: Double, _ message: String) {
      need(abs(one - other) <= within, "\(message): \(one) and \(other)")
    }
    until("page") { find("live") != nil }
    set("off")

    // AppKit measures the same text with the system font's own features.
    func width(_ parts: [(String, [(Int, Int)])]) -> Double {
      let text = NSMutableAttributedString()
      for (part, features) in parts {
        let settings = features.map {
          [NSFontDescriptor.FeatureKey.typeIdentifier: $0.0, .selectorIdentifier: $0.1]
        }
        let base = NSFont.systemFont(ofSize: 20)
        let font = NSFont(
          descriptor: base.fontDescriptor.addingAttributes([.featureSettings: settings]), size: 20)!
        text.append(NSAttributedString(string: part, attributes: [.font: font]))
      }
      return text.size().width
    }
    let small = [(kLowerCaseType, kLowerCaseSmallCapsSelector)]
    let all =
      small + [
        (kUpperCaseType, kUpperCaseSmallCapsSelector),
        (kNumberSpacingType, kMonospacedNumbersSelector),
      ]
    let title = "Read Later 読む"
    let widths = [
      "plain": width([(title, [])]), "bound": width([(title, [])]),
      "small": width([(title, small)]), "reset": width([(title, [])]),
      "all": width([("Read Later 12", all)]), "runs": width([("Read ", small), ("Later", [])]),
    ]
    need(widths["small"]! > widths["plain"]! + 2, "small capitals are no wider")
    for (name, expected) in widths { near(view(name).bounds.width, expected, 1, name) }
    near(ink("bound"), ink("plain"), 1, "without capitals")
    set("on")
    near(view("bound").bounds.width, widths["small"]!, 1, "bound capitals")
    let drawn = ink("bound")
    need(drawn > 0 && abs(drawn - ink("plain")) > 5, "capitals did not change the ink")

    let reader = MacParagraph.reader(view("small") as! SceneTextView)!
    let board = NSPasteboard.withUniqueName()
    defer { board.releaseGlobally() }
    reader.setSelectedRange(NSRange(location: 0, length: title.utf16.count))
    board.declareTypes(reader.writablePasteboardTypes, owner: nil)
    need(reader.writeSelection(to: board, types: reader.writablePasteboardTypes), "copy")
    need(board.string(forType: .string) == title, "copy changed the text")

    // A symbol takes its filled form only where one was asked for and exists.
    set("off")
    let outlined = ["star", "badge", "wifi", "opted"].map { ($0, ink($0)) }
    func face() -> Data? {
      (view("button") as? SceneControlView)?.symbol?.tiffRepresentation
    }
    let kept = face()
    set("on")
    for (name, before) in outlined {
      if name == "wifi" || name == "opted" {
        near(ink(name), before, 1, name)
      } else {
        need(ink(name) > before + 20, "\(name) is not filled: \(ink(name)) after \(before)")
        near(ink(name), ink("\(name)-fill"), 1, name)
      }
    }
    need(kept != nil && face() != kept, "the button's symbol is not filled")
    set("off")
    for (name, before) in outlined { near(ink(name), before, 1, "\(name) again") }

    // A line that was drawn closer still has all of its letters.
    func readerTightens(_ name: String = "reader") -> Bool? {
      let reader = MacParagraph.reader(view(name) as! SceneTextView)
      let style = reader?.textStorage?.attribute(.paragraphStyle, at: 0, effectiveRange: nil)
      return (style as? NSParagraphStyle)?.allowsDefaultTighteningForTruncation
    }
    let dialogs = MacDialogHost(background: false)
    dialogs.host = host
    host.dialogHostStorage = dialogs
    if !window.isKeyWindow { window.becomeKey() }
    need(host.performAccessiblePress(find("show")!), "open alert")
    func alert() -> NSAlert? { dialogs.openAlerts[find("alert")!]?.alert }
    until("alert") { alert()?.window.sheetParent === window }
    let reference = NSImage(systemSymbolName: "star.fill", accessibilityDescription: "Favourite")!
      .withSymbolConfiguration(.init(pointSize: 48, weight: .regular))!
    let filled = alert()?.icon?.tiffRepresentation == reference.tiffRepresentation
    alert()?.buttons[0].performClick(nil)
    until("close alert") { dialogs.openAlerts.isEmpty }
    need(filled, "alert icon differs from star.fill")

    need(host.performAccessiblePress(find("ask")!), "open prompt")
    func prompt() -> NSAlert? { dialogs.openAlerts[find("prompt")!]?.alert }
    until("prompt") { prompt()?.window.sheetParent === window }
    let close = prompt()!.buttons[0]
    need(!close.isEnabled, "Close initially enabled")
    for mode in ["on", "off", "on"] {
      need(host.deliverFieldText(nodeId: find("confirm")!, value: mode), mode)
      need(close.isEnabled == (mode == "on"), "Close did not follow " + mode)
    }
    close.performClick(nil)
    until("close prompt") {
      dialogs.openAlerts.isEmpty && host.snapshot?.text(find("mode")!) == "closed"
    }
    set("off")
    need(readerTightens() == true, "the selectable line should tighten")
    need(readerTightens("tracked") == false, "auto tightened a run with letter spacing")
    let word = ink("word")
    func whole(_ name: String) -> Bool { abs(ink(name) - word) < word * 0.02 }
    need(view("word").bounds.width > 88, "the word fits without tightening")
    for (name, tight) in [
      ("auto", true), ("no", false), ("yes", true), ("spaced", false), ("spaced-yes", true),
      ("live", true),
    ] {
      need(whole(name) == tight, "\(name): \(ink(name)) of \(word)")
    }
    set("on")
    need(readerTightens() == false, "selectable line still tightens")
    need(!whole("live"), "a live change still tightens")
    near(ink("live"), ink("no"), 1, "live")
  }
}
