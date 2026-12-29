extension ExactMacAppDelegate {
  private func require(
    _ condition: Bool, _ message: @autoclosure () -> String = "", line: Int = #line
  ) {
    if !condition {
      FileHandle.standardError.write(Data("VerticalWindow line \(line) \(message())\n".utf8))
      fatalError()
    }
  }

  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    NSApp.finishLaunching()
    let host = sessionView!
    let sample = "「今日は、ABCを読む。」"
    func id(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    var horizontal: [CGFloat] = []
    for size: CGFloat in [17, 34, 17] {
      let deadline = Date().addingTimeInterval(10)
      func preview() -> SceneTextView? {
        id("preview").flatMap { host.views[$0] as? SceneTextView }
      }
      while preview()?.label?.font.pointSize != size && Date() < deadline {
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      let runs = host.views[id("runs")!] as! SceneTextView
      require(runs.label!.runs.joined != nil && MacParagraph.reader(runs) == nil)
      runs.updateLayer()
      require(runs.layer!.contents != nil)
      let padded = host.views[id("padded")!] as! SceneTextView
      require(MacParagraph.reader(padded) != nil)
      let hit = macCharacterRange(padded, padded.convert(CGPoint(x: 84, y: 49), to: nil))
      require(hit == ",2,3", "padded A returned \(hit)")
      require(host.views[id("empty")!]!.bounds.size == .zero)
      let view = preview()!
      let label = view.label!
      require(label.font.pointSize == size)
      require(view.isAccessibilityElement() && view.accessibilityRole() == .staticText)
      require(view.accessibilityLabel() == sample)
      let layout = VerticalText(view.readerText(label), label.font, 40, 0, 130)
      require(view.bounds.size == CGSize(width: layout.extent, height: 130))
      view.updateLayer()
      let image = view.layer!.contents as! CGImage
      let bitmap = NSBitmapImageRep(cgImage: image)
      let width = bitmap.pixelsWide / layout.lines.count
      for start in stride(from: 0, to: bitmap.pixelsWide, by: width) {
        require(
          (start..<(start + width)).contains { x in
            (0..<bitmap.pixelsHigh).contains { bitmap.colorAt(x: x, y: $0)!.alphaComponent > 0 }
          })
      }
      let data = bitmap.representation(using: .png, properties: [:])!
      try! data.write(to: URL(fileURLWithPath: "preview-\(Int(size)).png"))
      let paragraph = host.views[id("reader")!] as! SceneTextView
      let reader = MacParagraph.reader(paragraph)!
      let range = NSRange(location: 1, length: 6)
      if !horizontal.isEmpty {
        compareColumns(host.views[id("later")!] as! SceneTextView)
      }
      let original = NSRange(location: 2, length: 3)
      if size == 17 {
        let rows = (0..<sample.utf16.count).map {
          reader.firstRect(forCharacterRange: NSRange(location: $0, length: 1), actualRange: nil)
            .minY
        }
        require(reader.layoutOrientation == .horizontal && Set(rows).count == 3)
        if !horizontal.isEmpty {
          require(reader.selectedRange() == range)
          require(rows == horizontal, "wrap changed from \(horizontal) to \(rows)")
          break
        }
        horizontal = rows
        reader.setSelectedRange(original)
        require(host.performAccessiblePress(id("size")!))
        continue
      }
      require(reader.selectedRange() == original, "selection \(reader.selectedRange())")
      reader.setSelectedRange(NSRange())
      require(reader.layoutOrientation == .vertical, "horizontal reader")
      compareColumns(paragraph)
      let latin = paragraph.convert(CGPoint(x: 60, y: 19), to: nil)
      require(macCharacterRange(paragraph, latin) == ",6,7")
      let today = view.convert(CGPoint(x: view.bounds.width - 20, y: 45), to: nil)
      require(macCharacterRange(view, today) == ",1,2")
      reader.setSelectedRange(range)
      let board = NSPasteboard.withUniqueName()
      defer { board.releaseGlobally() }
      board.clearContents()
      require(reader.writeSelection(to: board, types: [.init("NSStringPboardType")]))
      require(board.string(forType: .string) == "今日は、AB")
      while host.snapshot?.text(id("report")!) != "1:7:今日は、AB" {
        require(Date() < deadline, "expected two columns in reading order")
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      let window = reader.window!
      func mouse(_ type: NSEvent.EventType, _ x: CGFloat, _ y: CGFloat) -> NSEvent {
        NSEvent.mouseEvent(
          with: type, location: paragraph.convert(CGPoint(x: x, y: y), to: nil),
          modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime,
          windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 1,
          pressure: 1)!
      }
      reader.setSelectedRange(NSRange())
      NSApp.postEvent(mouse(.leftMouseUp, 60, 26), atStart: true)
      NSApp.postEvent(mouse(.leftMouseDragged, 60, 26), atStart: true)
      reader.mouseDown(with: mouse(.leftMouseDown, 84, 11))
      require(reader.selectedRange() == range, "drag selected \(reader.selectedRange())")
      require(host.performAccessiblePress(id("size")!))
    }
  }

  @MainActor private func compareColumns(_ view: SceneTextView) {
    let label = view.label!
    let text = view.readerText(label)
    let rect = view.bounds
    let layout = macColumns(text, label.font, label.lineHeight, rect.height)
    require(layout.lines.count == 2, "expected two columns")
    func centres(_ plain: Bool) -> [CGPoint] {
      let ctx = CGContext(
        data: nil, width: 384, height: 520, bitsPerComponent: 8, bytesPerRow: 1536,
        space: CGColorSpaceCreateDeviceRGB(),
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
      ctx.scaleBy(x: 4, y: 4)
      if plain {
        drawColumns(label, text, rect, ctx)
      } else {
        view.displayIgnoringOpacity(rect, in: NSGraphicsContext(cgContext: ctx, flipped: false))
      }
      let pixels = ctx.data!.assumingMemoryBound(to: UInt8.self)
      return (2...3).map { column in
        var ink = 0
        var x = 0
        var y = 0
        for j in 0..<520 {
          for i in (column * 96)..<(column * 96 + 96) {
            let alpha = Int(pixels[(j * 384 + i) * 4 + 3])
            ink += alpha
            x += i * alpha
            y += j * alpha
          }
        }
        require(ink > 0, "\(text.string) column \(column), plain \(plain)")
        return CGPoint(x: CGFloat(x) / CGFloat(4 * ink), y: CGFloat(y) / CGFloat(4 * ink))
      }
    }
    for (a, b) in zip(centres(true), centres(false)) {
      require(hypot(a.x - b.x, a.y - b.y) < 0.5, "ink moved from \(a) to \(b)")
    }
  }
}
