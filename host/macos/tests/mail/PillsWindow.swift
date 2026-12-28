extension ExactMacAppDelegate {
  /// Compares the pure red parts of each paragraph, line by line, with the widths of its text.
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("no window") }
    window.layoutIfNeeded()
    window.displayIfNeeded()
    let mono = NSFont.monospacedSystemFont(ofSize: 13, weight: .regular)
    let height = mono.ascender - mono.descender

    func paragraph(_ name: String) -> SceneTextView {
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let view = host.views[id] as? SceneTextView
      else { fatalError("no paragraph \(name)") }
      view.updateLayer(allowDefer: false)
      return view
    }
    /// In points from the top left corner of the line, and which upper corners are round.
    func pills(
      _ name: String, blue: Bool = false
    ) -> [(box: CGRect, left: Bool, right: Bool)] {
      let view = paragraph(name)
      guard let image = (view.trimInk ?? view.layer)?.contents
      else { fatalError("\(name) drew nothing") }
      // The picture has the color space of the display, where red is not pure on a wide one.
      let bitmap = NSBitmapImageRep(cgImage: image as! CGImage)
        .converting(to: .sRGB, renderingIntent: .default)!
      let scale = CGFloat(bitmap.pixelsHigh) / view.bitmapHeight
      func red(_ x: Int, _ y: Int) -> Bool {
        guard let color = bitmap.colorAt(x: x, y: y) else { return false }
        let (ink, other) = (color.redComponent, color.blueComponent)
        return color.alphaComponent > 0.9 && (blue ? other : ink) > 0.9
          && (blue ? ink : other) < 0.2 && color.greenComponent < 0.2
      }
      return (0..<max(1, Int(view.bounds.height / 22))).compactMap { line in
        var box = CGRect.null
        for y in Int(CGFloat(line) * 22 * scale)..<Int(CGFloat(line + 1) * 22 * scale) {
          for x in 0..<bitmap.pixelsWide where red(x, y) {
            box = box.union(CGRect(x: x, y: y, width: 1, height: 1))
          }
        }
        guard !box.isNull else { return nil }
        for y in [Int(box.minY) - 1, Int(box.maxY)] where (0..<bitmap.pixelsHigh).contains(y) {
          guard let edge = bitmap.colorAt(x: Int(box.midX), y: y), edge.redComponent > 0.5,
            edge.alphaComponent > 0.05
          else { continue }
          fatalError("\(name) has a soft edge in line \(line)")
        }
        return (
          CGRect(
            x: box.minX / scale, y: box.minY / scale - CGFloat(line) * 22,
            width: box.width / scale, height: box.height / scale),
          !red(Int(box.minX), Int(box.minY)), !red(Int(box.maxX) - 1, Int(box.minY))
        )
      }
    }
    /// Whether the letters stand in front of the pills on the screen.
    func hasLetters(_ name: String) -> Bool {
      let view = paragraph(name)
      let bitmap = view.bitmapImageRepForCachingDisplay(in: view.bounds)!
      view.cacheDisplay(in: view.bounds, to: bitmap)
      return (0..<bitmap.pixelsHigh).contains { y in
        (0..<bitmap.pixelsWide).contains { x in
          guard let color = bitmap.colorAt(x: x, y: y) else { return false }
          return color.alphaComponent > 0.9 && color.redComponent < 0.2
            && (1...6).contains { bitmap.colorAt(x: max(0, x - $0), y: y)?.redComponent ?? 0 > 0.9 }
        }
      }
    }
    func width(_ text: String, _ font: NSFont) -> CGFloat {
      (text as NSString).size(withAttributes: [.font: font]).width
    }
    func near(_ a: CGFloat, _ b: CGFloat) -> Bool { abs(a - b) <= 1 }

    // "Run exact check and then" / "exact build macos --" / "release now"
    let body = NSFont.systemFont(ofSize: 14)
    let check = width("exact check", mono)
    let build = width("exact build macos --", mono)
    let release = width("release", mono)
    for name in ["left", "center", "reader"] {
      let shown = pills(name)
      guard shown.count == 3 else { fatalError("\(name) has pills \(shown)") }
      // The second element wraps, so its two parts are round at one end only.
      for (line, (expected, left, right)) in [
        (check, true, true), (build, true, false), (release, false, true),
      ].enumerated() {
        let pill = shown[line]
        guard near(pill.box.width, expected), near(pill.box.height, height),
          pill.box.minY > 0.5, pill.box.maxY < 21.5
        else { fatalError("\(name) paints \(pill) in line \(line), wanted \(expected)") }
        guard pill.left == left, pill.right == right
        else { fatalError("\(name) has the wrong round ends in line \(line): \(pill)") }
      }
      let start = name == "center" ? (190 - build) / 2 : 0
      guard near(shown[1].box.minX, start) else { fatalError("\(name) starts at \(shown[1])") }
      guard name == "center" || near(shown[0].box.minX, width("Run ", body))
      else { fatalError("\(name) starts at \(shown[0])") }
    }
    guard let reader = MacParagraph.reader(paragraph("reader")),
      reader.string == "Run exact check and then exact build macos --release now"
    else { fatalError("the reader lost its text") }
    let view = paragraph("reader")
    guard reader.textStorage!.isEqual(to: view.readerText(view.label!))
    else { fatalError("the reader takes its unchanged text again") }
    for name in ["reader", "trimmed"] {
      guard hasLetters(name) else { fatalError("the pills of \(name) hide its text") }
    }

    // The box below the letters ends at the baseline, but not the pill.
    let trimmed = pills("trimmed")
    let large = NSFont.monospacedSystemFont(ofSize: 18, weight: .regular)
    guard trimmed.count == 1, near(trimmed[0].box.height, large.ascender - large.descender)
    else { fatalError("a trimmed paragraph cuts its pill: \(trimmed)") }
    let ink = paragraph("trimmed")
    guard let pill = ink.trimInk, let letters = MacParagraph.reader(ink)?.layer,
      pill.zPosition < letters.zPosition
    else { fatalError("a trimmed paragraph paints its pill over its text") }
    guard pill.frame.maxY >= ink.bounds.height - large.descender
    else { fatalError("the pill has no room below the baseline: \(pill.frame)") }

    // One box for the element, so its first letters stand in a corner of the tall one.
    let mixed = pills("mixed")
    let tall = NSFont.systemFont(ofSize: 16)
    guard mixed.count == 1, near(mixed[0].box.height, tall.ascender - tall.descender),
      !mixed[0].left, !mixed[0].right
    else { fatalError("two font sizes make two boxes: \(mixed)") }

    let nested = pills("nested")
    guard nested.count == 1, near(nested[0].box.minX, 0),
      near(nested[0].box.width, width("outer", mono))
    else { fatalError("the nearest background is not the one that shows: \(nested)") }

    let space = pills("space")
    guard space.count == 2, near(space[0].box.width, width("exact build", mono)),
      near(space[1].box.width, width("macos", mono))
    else { fatalError("the space at a wrap has a background: \(space)") }

    let short = pills("short")
    // The last line fits more letters before its ellipsis than it holds when it wraps.
    guard short.count == 2, short[1].box.minX < 1, short[1].box.maxX > build + 4,
      short[1].box.maxX < 190 - width("\u{2026}", mono) + 1
    else { fatalError("a shortened pill does not end at its ellipsis: \(short)") }
    guard short[1].left, !short[1].right
    else { fatalError("a pill that goes on behind its ellipsis has a round end: \(short)") }
    // Right to left, the element starts at the right and ends at the left of the last line.
    let hebrew = pills("hebrew").map { [$0.left, $0.right] }
    guard hebrew == [[false, true], [true, false]]
    else { fatalError("a pill from right to left has the wrong round ends: \(pills("hebrew"))") }
    let cut = pills("cut")
    guard cut.count == 2, cut[1].left, !cut[1].right
    else { fatalError("a pill that goes on in a hidden line has a round end: \(cut)") }
    guard pills("hidden").isEmpty else { fatalError("a hidden pill shows \(pills("hidden"))") }

    func over() -> [String] {
      let id = host.testIds.first { $0.value == "over" }!.key
      return (host.snapshot?.text(id) ?? "").components(separatedBy: ",")
    }
    func same(_ a: CGRect, _ b: CGRect, _ by: CGFloat) -> Bool {
      let gaps: [CGFloat] = [a.minX - b.minX, a.maxX - b.maxX, a.minY - b.minY, a.maxY - b.maxY]
      return gaps.allSatisfy { abs($0) <= by }
    }
    if !window.isKeyWindow { window.becomeKey() }
    for name in ["edged", "edged-reader"] {
      // The border of an element stands around its room, and a wrap leaves it open.
      let (fills, edges) = (pills(name), pills(name, blue: true))
      guard fills.count == 2, edges.count == 2,
        near(fills[0].box.width, width("exact check and", mono) + 6),
        near(fills[1].box.width, width("then build", mono) + 10)
      else { fatalError("\(name) paints \(fills) and \(edges)") }
      for line in 0..<2 {
        let (fill, edge) = (fills[line].box, edges[line].box)
        let around = CGRect(
          x: line == 0 ? fill.minX - 2 : fill.minX, y: fill.minY - 2, width: fill.width + 2,
          height: fill.height + 4)
        guard same(edge, around, 0.5)
        else { fatalError("line \(line) of \(name) has the border \(edge) around \(fill)") }
      }
      // A pointer over an element hands over its box in that line.
      func point(_ x: CGFloat, _ y: CGFloat) {
        host.updatePointerTarget(
          windowPoint: paragraph(name).convert(NSPoint(x: x, y: y), to: nil))
        let limit = Date().addingTimeInterval(8)
        let inside = over().first
        while over().first == inside, Date() < limit {
          _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
        }
      }
      let last = edges[1].box
      point(last.midX, 22 + last.midY)
      let shown = paragraph(name).convert(last.offsetBy(dx: 0, dy: 22), to: host.pointerRoot)
      let found = over()
      let numbers = found.dropFirst().dropLast().compactMap { Double($0).map { CGFloat($0) } }
      guard found.first == "true", found.last == "mouse", numbers.count == 4,
        same(CGRect(x: numbers[0], y: numbers[1], width: numbers[2], height: numbers[3]), shown, 1)
      else { fatalError("a pointer over \(shown) of \(name) says \(found)") }
      point(2, 11)
      guard over() == ["false", "0", "0", "0", "0", "mouse"]
      else { fatalError("a pointer leaves \(name) with \(over())") }
    }

    // Room at both ends of an element belongs to its pill, and a wrap leaves none at the cut:
    // "Run exact check and" / "then exact build macos" / "--release now"
    let macos = width("exact build macos", mono)
    for name in ["padded", "padded-reader"] {
      let shown = pills(name)
      guard shown.count == 3 else { fatalError("\(name) has pills \(shown)") }
      for (line, wanted) in [check + 16, macos + 6, width("--release", mono) + 10].enumerated() {
        guard near(shown[line].box.width, wanted)
        else { fatalError("\(name) paints \(shown[line]) in line \(line), wanted \(wanted)") }
      }
      guard near(shown[0].box.minX, width("Run ", body)), shown[0].left, shown[0].right,
        shown[1].left, !shown[1].right, !shown[2].left, shown[2].right
      else { fatalError("\(name) starts or ends at \(shown)") }
      // The room of an element is no character, and the text after it keeps its place.
      let (view, box) = (paragraph(name), shown[0].box)
      for (x, wanted) in [
        (box.minX + 3, ",-1,-1"), (box.minX + 8, ",4,5"),
        (box.maxX + width(" ", body) + 2, ",16,17"),
      ] {
        let point = view.convert(NSPoint(x: x, y: box.midY), to: nil)
        let range = macCharacterRange(view, point)
        guard range == wanted
        else { fatalError("\(name) has the character \(range) at \(x), wanted \(wanted)") }
      }
    }
    let shortened = pills("padded-short")
    guard shortened.count == 2, near(shortened[0].box.width, check + 16), shortened[1].left,
      near(shortened[1].box.width, macos + 6),
      shortened[1].box.maxX < 190 - width("\u{2026}", mono) + 1
    else { fatalError("a shortened pill loses its room: \(shortened)") }
    for (name, room, after) in [
      ("padded-alone", 16.0, 0), ("padded-outer", 14, width("x", body)),
    ] {
      let gap = name == "padded-outer" ? width(" ", body) - width(" ", mono) : 0
      let space = name == "padded-outer" ? width(" ", mono) : 0
      let (shown, wanted) = (pills(name), check + space + gap + CGFloat(room))
      guard shown.count == 1, near(shown[0].box.width, wanted), shown[0].left, shown[0].right,
        near(paragraph(name).bounds.width, wanted + after)
      else { fatalError("\(name) is \(paragraph(name).bounds) with \(shown), wanted \(wanted)") }
    }
    // A symbol stands on the baseline of its line, in the pill of its element. The pointer above
    // changed its color, and it keeps its place.
    func symbol(_ name: String, in owner: String) -> CGRect {
      let view = host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] }!
      return view.convert(view.bounds, to: paragraph(owner))
    }
    let place = symbol("star", in: "icon")
    let baseline = (22 - (body.ascender - body.descender)) / 2 + body.ascender
    guard near(place.minX, width("Uses ", body) + 4), near(place.width, 12),
      near(place.maxY, baseline), near(place.height, 10)
    else { fatalError("a symbol stands at \(place), not on \(baseline)") }
    guard case let pill = pills("icon"), pill.count == 1,
      near(pill[0].box.width, 4 + 12 + width("chip", body) + 4)
    else { fatalError("the pill of a symbol is \(pills("icon"))") }
    guard case let lost = symbol("lost", in: "hidden"), !lost.isEmpty,
      !lost.intersects(paragraph("hidden").bounds)
    else { fatalError("a symbol in a hidden line stands at \(symbol("lost", in: "hidden"))") }
    let words = "Run exact check and then exact build macos --release now"
    guard
      paragraph("padded").accessibilityValue() as? String == words
        || paragraph("padded").accessibilityLabel() == words
    else { fatalError("a padded paragraph says something else") }
    guard let padded = MacParagraph.reader(paragraph("padded-reader")),
      padded.accessibilityValue() == words
    else { fatalError("a padded reader says something else") }
    padded.setSelectedRange(NSRange(location: 0, length: padded.string.utf16.count))
    let board = NSPasteboard(name: NSPasteboard.Name("exact-padded"))
    guard padded.writeSelection(to: board, types: [.string]),
      board.string(forType: .string) == words
    else { fatalError("a padded reader copies \(board.string(forType: .string) ?? "nothing")") }
    board.releaseGlobally()

    var count = 0
    func press(_ name: String) {
      let id = host.testIds.first { $0.value == name }!.key
      guard host.performAccessiblePress(id) else { fatalError("\(name) takes no press") }
      count = 1 - count
      let limit = Date().addingTimeInterval(8)
      while pills("turned").count != count {
        guard Date() < limit else { fatalError("\(name) turns nothing: \(pills("turned"))") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    guard pills("turned").isEmpty else { fatalError("a clear background shows") }
    for _ in 0..<2 { press("turn") }
    // The paragraph draws the element, which has no box of its own.
    for (name, owner, wanted) in [
      ("run", "pressed", width("turn", body) + 20),
      ("reader-run", "pressed-reader", width("turn", body)),
    ] {
      let view = paragraph(owner)
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let run = host.views[id] as? SceneLinkTextView, let (_, box) = run.inlineBox
      else { fatalError("\(name) has no box") }
      guard near(box.minX, width("Now ", body)), near(box.width, wanted)
      else { fatalError("\(name) has the box \(box), wanted \(wanted)") }
      for (x, hit) in [(box.midX, true), (box.minX - 4, false), (box.maxX + 4, false)] {
        let point = view.convert(NSPoint(x: x, y: box.midY), to: nil)
        guard (host.contentHit(at: point) === run) == hit
        else { fatalError("\(name) at \(x) of \(box) hits \(host.contentHit(at: point) as Any)") }
      }
      guard run.accessibilityRole() == .button else { fatalError("\(name) is no button") }
      let text = view.readerText(view.label!)
      let inks = ["turn", "Now"].map { word in
        let at = (text.string as NSString).range(of: word).location
        return text.attribute(.foregroundColor, at: at, effectiveRange: nil) as? NSColor
      }
      guard inks[0] == inks[1] else { fatalError("\(name) has the ink of a link") }
      press(name)
    }
    // The symbol follows the text before it, also when the paragraph keeps its size.
    for (words, count) in [("It uses ", 1), ("Uses ", 0)] {
      press("turn")
      window.layoutIfNeeded()
      guard pills("turned").count == count,
        near(symbol("star", in: "icon").minX, width(words, body) + 4)
      else { fatalError("a symbol behind \(words) stands at \(symbol("star", in: "icon"))") }
    }
  }
}
