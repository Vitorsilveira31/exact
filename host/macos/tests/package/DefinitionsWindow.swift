@MainActor private var shown:
  (view: NSView, word: NSAttributedString?, range: NSRange?, at: NSPoint)?

extension NSView {
  @objc fileprivate func recordDefinition(_ word: NSAttributedString?, at point: NSPoint) {
    shown = (self, word, nil, point)
  }
  @objc fileprivate func recordDefinition(
    _ word: NSAttributedString?, range: NSRange, options: [NSView.DefinitionOptionKey: Any]?,
    baseline: ((NSRange) -> NSPoint)?
  ) {
    shown = (self, word, range, .zero)
  }
}

extension NSApplication {
  @objc fileprivate var alwaysActive: Bool { true }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    func swap(_ type: AnyClass, _ from: Selector, _ to: Selector) {
      method_exchangeImplementations(
        class_getInstanceMethod(type, from)!, class_getInstanceMethod(type, to)!)
    }
    swap(
      NSView.self, #selector(NSView.showDefinition(for:at:)),
      #selector(NSView.recordDefinition(_:at:)))
    // A text view has its own version of this one.
    swap(
      NSTextView.self, #selector(NSView.showDefinition(for:range:options:baselineOriginProvider:)),
      #selector(NSView.recordDefinition(_:range:options:baseline:)))
    swap(
      NSApplication.self, #selector(getter: NSApplication.isActive),
      #selector(getter: NSApplication.alwaysActive))
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let host = sessionView, let window else { fatalError("Missing window") }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func state() -> String? { find("state").flatMap { host.snapshot?.text($0) } }
    // An optimized build drops the text of a precondition.
    func expect(_ holds: Bool, _ label: String) {
      if !holds { fatalError("\(label): \(state() ?? "no state"), \(shown.debugDescription)") }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(10)
      while !ready() {
        expect(Date() < limit, "waiting for \(label)")
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func press(_ name: String) {
      guard let view = find(name).flatMap({ host.views[$0] }), view.accessibilityPerformPress()
      else { fatalError("Cannot press \(name)") }
    }
    var answers = 0
    func define(_ button: String) {
      shown = nil
      answers += 1
      press(button)
      until(button) { shown != nil && state() == "\(answers) shown" }
    }
    // The ink of a flipped view, one byte a point.
    func ink(_ size: CGSize, _ draw: (CGContext) -> Void) -> (Int, Int, [UInt8]) {
      let (width, height) = (Int(size.width) + 4, Int(size.height) + 4)
      var bytes = [UInt8](repeating: 255, count: width * height)
      bytes.withUnsafeMutableBytes { raw in
        let context = CGContext(
          data: raw.baseAddress, width: width, height: height, bitsPerComponent: 8,
          bytesPerRow: width, space: CGColorSpaceCreateDeviceGray(),
          bitmapInfo: CGImageAlphaInfo.none.rawValue)!
        context.translateBy(x: 0, y: CGFloat(height))
        context.scaleBy(x: 1, y: -1)
        draw(context)
      }
      return (width, height, bytes)
    }
    // The word drawn at the baseline that AppKit got covers the word on the screen.
    func matches(_ name: String, _ letters: String) {
      guard let got = shown, let word = got.word else { fatalError("\(name) has no word") }
      expect(word.string == letters, name)
      let view = got.view
      let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
      view.cacheDisplay(in: view.bounds, to: bitmap)
      let (width, height, text) = ink(view.bounds.size) { context in
        context.saveGState()
        context.translateBy(x: 0, y: view.bounds.height)
        context.scaleBy(x: 1, y: -1)
        context.draw(bitmap.cgImage!, in: view.bounds)
        context.restoreGState()
      }
      func distance(_ dx: CGFloat, _ dy: CGFloat) -> Int {
        let line = CTLineCreateWithAttributedString(word)
        let (_, _, drawn) = ink(view.bounds.size) { context in
          // Glyph text is painted without font smoothing.
          context.setShouldSmoothFonts(view is SceneTextView)
          context.textMatrix = CGAffineTransform(scaleX: 1, y: -1)
          context.textPosition = CGPoint(x: got.at.x + dx, y: got.at.y + dy)
          CTLineDraw(line, context)
        }
        let box = CGRect(
          x: got.at.x,
          y: got.at.y
            - CTFontGetAscent(word.attribute(.font, at: 0, effectiveRange: nil) as! CTFont),
          width: CTLineGetTypographicBounds(line, nil, nil, nil), height: 200)
        var sum = 0
        for y in 0..<height where CGFloat(y) >= box.minY && CGFloat(y) < got.at.y {
          for x in 0..<width where CGFloat(x) >= box.minX && CGFloat(x) < box.maxX {
            sum += abs(Int(text[y * width + x]) - Int(drawn[y * width + x]))
          }
        }
        return sum
      }
      let here = distance(0, 0)
      for (dx, dy) in [(1, 0), (-1, 0), (0, 1), (0, -1)] {
        let there = distance(CGFloat(dx), CGFloat(dy))
        print(name, got.at, here, dx, dy, there)
        expect(here * 2 < there, "\(name) is off its baseline")
      }
    }
    until("mount") { find("state") != nil }
    window.makeKeyAndOrderFront(nil)
    window.layoutIfNeeded()
    // The page with the virtualized list has balanced lines, so all its text is glyphs.
    let glyphs = find("b") != nil
    func painted() -> Bool {
      String(describing: type(of: shown!.view)) == (glyphs ? "MacGlyphTextView" : "SceneTextView")
    }
    for wide in [false, true] {
      if wide {
        press("widen")
        until("wide") { host.views[find("line")!]!.bounds.width > 400 }
      }
      define("to-head")
      matches("head", "Harbour")
      // The word itself comes before a longer word that starts with it.
      define("to-line")
      matches("line", "harbour")
      expect(painted(), "line")
      define("to-mixed")
      matches("mixed", "harbour")
      define("to-reader")
      if glyphs {
        matches("reader", "harbour")
      } else {
        expect(shown?.range == NSRange(location: 7, length: 7), "reader")
      }
      define("to-far")
      matches("far", "harbour")
    }
    // Without an element, the word of the pressed button counts.
    define("here")
    expect(shown?.word?.string == "harbour" && painted(), "here")
    define("other")
    let button = host.views[find("other")!]!
    expect(shown?.view === button && button.bounds.contains(shown!.at), "other")
    // A word gets no definition if it is out of sight or gone, or if two elements have its id.
    for hide in ["scroll", "drop", "long", "twin"] {
      if hide == "scroll" {
        let list = host.views[find("list")!] as! NSScrollView
        list.contentView.scroll(to: NSPoint(x: 0, y: 200))
        list.reflectScrolledClipView(list.contentView)
      } else if hide == "drop" {
        press("drop")
        until("drop") { find("last") == nil }
      }
      shown = nil
      answers += 1
      press(["scroll": "to-far", "drop": "to-last"][hide] ?? "to-\(hide)")
      until(hide) { state() == "\(answers) refused" }
      expect(shown == nil, hide)
    }
  }
}
