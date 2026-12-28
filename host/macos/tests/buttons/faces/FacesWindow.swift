extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("no window") }
    func expect(_ holds: Bool, _ message: String = "", line: UInt = #line) {
      if !holds { fatalError("line \(line): \(message)") }
    }
    // AppKit tints a bezel only in the key window.
    if !window.isKeyWindow { window.becomeKey() }
    func control(_ name: String) -> SceneControlView {
      guard let id = host.testIds.first(where: { $0.value == name })?.key,
        let box = host.views[id] as? SceneControlView
      else { fatalError("no \(name): \(host.sessionError())") }
      return box
    }
    func face(_ name: String) -> MacButtonFace {
      control(name).subviews.compactMap { $0 as? MacButtonFace }.first!
    }
    func press(_ name: String) {
      expect(control(name).accessibilityPerformPress())
      window.layoutIfNeeded()
    }
    func colour(_ hex: UInt32) -> NSColor { packedNSColor(hex << 8 | 0xff) }

    let reference = NSButton(title: "", target: nil, action: nil)
    reference.setAccessibilityElement(false)
    host.addSubview(reference)
    defer { reference.removeFromSuperview() }
    /// What the reference draws, in the unflipped bitmap that the face uses.
    func native() -> Data {
      let size = reference.bounds.size
      let image = macDrawBitmap(size, window.backingScaleFactor) { context in
        context.translateBy(x: 0, y: size.height)
        context.scaleBy(x: 1, y: -1)
        NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: true)
        reference.effectiveAppearance.performAsCurrentDrawingAppearance {
          reference.cell!.draw(withFrame: reference.bounds, in: reference)
        }
      }!
      return image.dataProvider!.data! as Data
    }
    /// The bezel is the colour asked for, and the label stands out from it.
    func checkInk(_ image: CGImage, _ bezel: NSColor, _ state: String) {
      func channels(_ colour: NSColor) -> [Double] {
        let colour = colour.usingColorSpace(.sRGB)!
        return [colour.redComponent, colour.greenComponent, colour.blueComponent].map(Double.init)
      }
      func luminance(_ colour: NSColor) -> Double {
        let linear = channels(colour).map {
          $0 <= 0.04045 ? $0 / 12.92 : pow(($0 + 0.055) / 1.055, 2.4)
        }
        return 0.2126 * linear[0] + 0.7152 * linear[1] + 0.0722 * linear[2]
      }
      let pixels = NSBitmapImageRep(cgImage: image)
      let middle = pixels.pixelsHigh / 2
      let scale = Int(window.backingScaleFactor)
      // Above the capitals.
      let edge = pixels.colorAt(x: pixels.pixelsWide / 2, y: middle - 8 * scale)!
      let far = zip(channels(edge), channels(bezel)).map { abs($0 - $1) }.max()!
      expect(edge.alphaComponent > 0.99 && far < 0.08, "\(state) has the bezel \(edge)")
      let ground = luminance(edge)
      let contrast = (6 * scale..<pixels.pixelsWide - 6 * scale).map { x -> Double in
        let ink = luminance(pixels.colorAt(x: x, y: middle)!)
        return (max(ink, ground) + 0.05) / (min(ink, ground) + 0.05)
      }.max()!
      expect(contrast >= 4.5, "\(state) has a label with contrast \(contrast)")
    }
    /// The face draws as the system button does, at the size that button wants.
    var stepIndex = 0
    func check(
      _ name: String, title: NSAttributedString? = nil, bezel: NSColor? = nil,
      size: NSControl.ControlSize = .regular, pressed: Bool = false, fits: Bool = true
    ) {
      let view = face(name)
      let box = control(name)
      let destructive = name == "delete" || (name == "app" && stepIndex == 0)
      let shaped = name == "known" && stepIndex < 2
      if #available(macOS 26.0, *) {
        reference.borderShape =
          shaped ? (stepIndex == 0 ? .capsule : .roundedRectangle) : .automatic
      }
      reference.hasDestructiveAction = destructive
      if name == "app" || name == "delete" {
        let probe = NSButton()
        probe.cell = view.cell
        view.cell.controlView = probe
        let id = host.testIds.first { $0.value == name }!.key
        macButtonRole(view, host.snapshot!, id)
        expect(view.cell.controlView === probe, "unchanged role reattached cell")
        expect(probe.hasDestructiveAction == destructive, "wrong destructive role")
        expect(window.defaultButtonCell !== view.cell)
      }
      reference.controlSize = size
      reference.font = .systemFont(ofSize: NSFont.systemFontSize(for: size))
      if title != nil { reference.font = view.cell.font }
      reference.alignment = view.cell.alignment
      reference.bezelStyle = title == nil ? .push : .flexiblePush
      reference.title = view.cell.title
      if let title { reference.attributedTitle = title }
      reference.bezelColor = box.isDisabled ? nil : bezel
      reference.isEnabled = !box.isDisabled
      reference.highlight(pressed)
      reference.frame = NSRect(origin: NSPoint(x: -400, y: 0), size: view.bounds.size)
      window.layoutIfNeeded()
      let natural = reference.cell!.cellSize
      let state = "\(name) \(window.effectiveAppearance.name.rawValue) pressed \(pressed)"
      print("Faces \(state) \(view.bounds.size) \(natural)")
      if fits {
        expect(
          view.cell.cellSize == natural && view.bounds.width == ceil(natural.width),
          "\(state) is \(view.bounds.size), \(view.cell.cellSize), not \(natural)")
      }
      if title != nil {
        expect(
          view.bounds.height == natural.height,
          "\(state) is \(view.bounds.height) high, not \(natural.height)")
      }
      box.setPressed(pressed)
      box.updateLayer()
      view.updateLayer()
      let image = view.layer!.contents as! CGImage
      let drawn = image.dataProvider!.data! as Data
      box.setPressed(false)
      if #available(macOS 26.0, *), shaped {
        expect(view.bounds.size == CGSize(width: 96, height: 32))
        let focus = macDrawBitmap(box.bounds.size, 2) { _ in box.drawFocusRingMask() }!
        let mask = macDrawBitmap(box.bounds.size, 2) { _ in reference.drawFocusRingMask() }!
        expect(focus.dataProvider!.data! as Data == mask.dataProvider!.data! as Data, "focus mask")
        if stepIndex == 0 {
          reference.borderShape = .automatic
          expect(drawn != native(), "capsule kept the default outline")
          reference.borderShape = .capsule
        }
      }
      expect(drawn == native(), "\(state) differs from the system's button")
      if let bezel, title == nil, !pressed, !box.isDisabled { checkInk(image, bezel, state) }
    }
    func lines(
      _ next: String, _ top: NSFont, _ bottom: NSFont, _ alignment: NSTextAlignment = .center,
      top ink: NSColor? = nil, bottom second: NSColor? = nil
    ) -> NSAttributedString {
      let paragraph = NSMutableParagraphStyle()
      paragraph.alignment = alignment
      paragraph.lineBreakMode = .byTruncatingTail
      let text = NSMutableAttributedString()
      for (line, font, ink) in [("Good\u{2029}", top, ink), (next, bottom, second)] {
        var run: [NSAttributedString.Key: Any] = [.font: font, .paragraphStyle: paragraph]
        run[.foregroundColor] = ink
        text.append(NSAttributedString(string: line, attributes: run))
      }
      return text
    }
    let regular = NSFont.systemFont(ofSize: 13)
    let footnote = NSFont.preferredFont(forTextStyle: .footnote)
    expect(footnote.pointSize == 10)

    /// Every face where it stands in the window.
    func capture(_ name: String) {
      let image = macDrawBitmap(host.bounds.size, 2) { context in
        window.effectiveAppearance.performAsCurrentDrawingAppearance {
          context.setFillColor(NSColor.windowBackgroundColor.cgColor)
        }
        context.fill(host.bounds)
        for case let box as SceneControlView in host.views.values {
          for case let face as MacButtonFace in box.subviews {
            box.updateLayer()
            face.updateLayer()
            var frame = face.convert(face.bounds, to: host)
            frame.origin.y = host.bounds.height - frame.maxY
            context.draw(face.layer!.contents as! CGImage, in: frame)
          }
        }
      }!
      try! NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])!.write(
        to: URL(fileURLWithPath: "\(name).png"))
    }
    /// How many of the rows between two heights of a face, as parts of it, have dark pixels.
    func ink(_ name: String, _ from: Double, _ to: Double) -> Int {
      let view = face(name)
      let pixels = NSBitmapImageRep(cgImage: view.layer!.contents as! CGImage)
      let rows = Int(Double(pixels.pixelsHigh) * from)..<Int(Double(pixels.pixelsHigh) * to)
      return rows.filter { y in
        (0..<pixels.pixelsWide).contains { pixels.colorAt(x: $0, y: y)!.alphaComponent > 0.5 }
      }.count
    }
    /// Where a face has its star, as a part of the height. It is wider than any part of a letter.
    func symbolRow(_ name: String) -> Double {
      let pixels = NSBitmapImageRep(cgImage: face(name).layer!.contents as! CGImage)
      func run(_ y: Int) -> Int {
        var (best, now) = (0, 0)
        for x in 0..<pixels.pixelsWide {
          now = pixels.colorAt(x: x, y: y)!.alphaComponent > 0.8 ? now + 1 : 0
          best = max(best, now)
        }
        return best
      }
      let widest = (0..<pixels.pixelsHigh).max { run($0) < run($1) }!
      return Double(widest) / Double(pixels.pixelsHigh)
    }
    func checkStacks(_ next: String, dark: Bool) {
      let accent = colour(dark ? 0x7fe0a8 : 0x0b6b3a)
      check("plain", title: lines(next, regular, footnote))
      check("stacked", title: lines(next, regular, footnote), bezel: accent)
      check("stacked", title: lines(next, regular, footnote), bezel: accent, pressed: true)
      check(
        "mini", title: lines(next, .systemFont(ofSize: 9), .systemFont(ofSize: 9)), size: .mini)
      check("small", title: lines(next, .systemFont(ofSize: 11), footnote), size: .small)
      check("large", title: lines(next, regular, footnote), size: .large)
      let red = colour(dark ? 0xff8080 : 0xc00000)
      check(
        "own",
        title: lines(
          next, .systemFont(ofSize: 15), .systemFont(ofSize: 20, weight: .bold), bottom: red))
      let blue = colour(0x0000c0)
      check("inked", title: lines(next, regular, footnote, top: blue, bottom: blue))
      check("leading", title: lines(next, regular, footnote, .left), fits: false)
      check("trailing", title: lines(next, regular, footnote, .right), fits: false)
      let symbol = control("symbol").bounds.height
      expect(symbol >= face("symbol").cell.cellSize.height && symbol > 45, "\(symbol)")
      // Both lines show where the author leaves less room than AppKit wants.
      expect(control("short").bounds.height == 30 && ink("short", 0.65, 1) > 6, "short")
      expect(control("narrow").bounds.width == 70 && ink("narrow", 0.55, 1) > 6, "narrow")
      expect(symbolRow("symbol") < 0.5, "the symbol is at \(symbolRow("symbol"))")
      expect(symbolRow("below") > 0.5, "the symbol below is at \(symbolRow("below"))")
      expect(control("row").bounds.height < control("plain").bounds.height)
      for name in ["plain", "stacked", "symbol", "below", "row"] {
        let button = control(name)
        expect(button.accessibilityLabel() == "Good \(next)")
        expect(button.accessibilityRole() == .button && button.isAccessibilityElement())
        expect(!button.subviews.contains { $0.isAccessibilityElement() })
      }
    }
    let app: [UInt32] = [0x0b6b3a, 0x7fe0a8]
    if #available(macOS 26.0, *) {
      try! Data().write(to: URL(fileURLWithPath: "shape-supported"))
      check("radius")
      check("zero")
    }
    let reused = face("app")
    let beforeReturn = control("plain").accessibilityLabel()
    let enter = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: [],
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, characters: "\r", charactersIgnoringModifiers: "\r", isARepeat: false,
      keyCode: 36)!
    expect(!window.performKeyEquivalent(with: enter), "Return took a default action")
    expect(control("plain").accessibilityLabel() == beforeReturn, "Return pressed Delete")
    let steps: [[UInt32]] = [[0xfde047, 0x7a1fa2], [0x7a1fa2, 0xfde047], app]
    for (step, around) in steps.enumerated() {
      reference.controlSize = step == 0 ? .small : .regular
      reference.bezelStyle = .push
      let diameter = reference.cell!.cellSize.height
      expect(!face("dynamic").faceSpec.circle, "a titled button uses the capsule fallback")
      let padded = control("padded").bounds
      expect(
        padded.width == diameter + 24 && padded.height == padded.width,
        "circle diameter with padding \(padded)")
      for name in ["close", "more"] {
        let cell = face(name).cell
        let box = control(name).bounds
        let mask = macDrawBitmap(box.size, 2) { _ in control(name).drawFocusRingMask() }!
        let pixels = NSBitmapImageRep(cgImage: mask)
        expect(pixels.colorAt(x: 4, y: 4)!.alphaComponent < 0.1, "square focus mask")
        expect(pixels.colorAt(x: mask.width / 2, y: mask.height / 2)!.alphaComponent > 0.9)
        control(name).setPressed(true)
        control(name).updateLayer()
        expect(cell.isHighlighted, "missing press feedback")
        control(name).setPressed(false)
        control(name).updateLayer()
        expect(!cell.isHighlighted)
        expect(
          cell.controlSize == reference.controlSize,
          "\(name) step \(step) has size \(cell.controlSize)")
        expect(cell.bezelStyle == .circular && cell.imagePosition == .imageOnly, name)
        expect(
          box.width == diameter && box.height == diameter, "\(name) \(box) expected \(diameter)")
      }
      for dark in [false, true] {
        window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
        host.refreshAllAppearances()
        let near = colour(around[dark ? 1 : 0])
        let own = colour(app[dark ? 1 : 0])
        for pressed in [false, true] {
          check("prominent", bezel: near, pressed: pressed)
          check("filled", bezel: near, pressed: pressed)
          check("delete", pressed: pressed)
          check("app", bezel: own, pressed: pressed)
          if #available(macOS 26.0, *) { check("known", pressed: pressed, fits: false) }
          check("inner", bezel: own, pressed: pressed)
        }
        check("bordered")
        if #available(macOS 26.0, *) {
          let glass = control("glass").subviews.first!.subviews.first as! NSGlassEffectView
          let tint = glass.tintColor!.usingColorSpace(.sRGB)!
          let wanted = near.usingColorSpace(.sRGB)!
          expect(
            abs(tint.redComponent - wanted.redComponent) < 0.01
              && abs(tint.blueComponent - wanted.blueComponent) < 0.01,
            "the glass is \(tint), not \(wanted), step \(step) dark \(dark)")
        }
        press("lock")
        check("prominent", bezel: near)
        check("app", bezel: own)
        check("delete")
        let muted = host.testIds.first { $0.value == "muted" }!.key
        expect(
          snapshotEffectRow(host.snapshot!, muted)?.disabled_styled == 1, "missing disabled look")
        for name in ["opacity", "muted", "known", "delete"] {
          expect(!face(name).cell.isEnabled, "enabled disabled cell " + name)
          let alpha = name == "opacity" ? 0.8 : 1.0
          expect(abs(control(name).alphaValue - alpha) < 0.001, "wrong alpha " + name)
        }
        if #available(macOS 26.0, *) { check("known", fits: false) }
        press("lock")
        check("prominent", bezel: near)
        capture("step\(step)-\(dark ? "dark" : "light")")
      }
      press("lock")
      stepIndex += 1
      press("recolour")
      expect(face("app") === reused, "replaced the face on a role change")
      check("known", fits: false)
      press("lock")
    }
    window.appearance = NSAppearance(named: .aqua)
    host.refreshAllAppearances()

    let mounted = face("stacked")
    let width = control("stacked").bounds.width
    checkStacks("10 minutes", dark: false)
    press("grade")
    checkStacks("a week and 2 days", dark: false)
    expect(face("stacked") === mounted && control("stacked").bounds.width > width)
    window.appearance = NSAppearance(named: .darkAqua)
    host.refreshAllAppearances()
    checkStacks("a week and 2 days", dark: true)
    capture("stacks-dark")
    window.appearance = NSAppearance(named: .aqua)
    host.refreshAllAppearances()
    press("grade")
    expect(control("plain").accessibilityLabel() == "Good")
    expect(face("plain").cell.title == "Good" && face("plain").cell.bezelStyle == .push)
    check("stacked", bezel: colour(app[0]))
    press("grade")
    checkStacks("10 minutes", dark: false)
    capture("stacks")
  }
}
