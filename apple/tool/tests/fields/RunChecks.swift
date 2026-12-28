import UIKit

private final class HoverSample: UIEvent {
  override var type: UIEvent.EventType { .hover }
}

/// Measures, presses, speaks and copies paragraphs whose elements have padding, a border or a
/// `hover`.
@MainActor final class RunChecks {
  private weak var host: SessionView?
  private var failures: [String] = []

  init(_ host: SessionView) {
    self.host = host
    host.overrideUserInterfaceStyle = .light
    wait({ self.label("presses").text == "0" }) { self.read() }
  }

  private func view(_ name: String) -> UIView {
    host?.views.values.first { $0.accessibilityIdentifier == name } ?? UIView()
  }

  private func label(_ name: String) -> UILabel { view(name) as? UILabel ?? UILabel() }

  private func check(_ holds: Bool, _ claim: String) {
    if !holds { failures.append(claim) }
  }

  private func near(_ a: CGFloat, _ b: CGFloat) -> Bool { abs(a - b) <= 1 }

  private func pixels(_ view: UIView) -> (bytes: [UInt8], width: Int, height: Int) {
    let format = UIGraphicsImageRendererFormat()
    format.scale = 4
    let image = UIGraphicsImageRenderer(bounds: view.bounds, format: format).image { _ in
      view.drawHierarchy(in: view.bounds, afterScreenUpdates: true)
    }.cgImage!
    let (width, height) = (image.width, image.height)
    var bytes = [UInt8](repeating: 0, count: width * height * 4)
    bytes.withUnsafeMutableBytes {
      CGContext(
        data: $0.baseAddress, width: width, height: height, bitsPerComponent: 8,
        bytesPerRow: width * 4, space: CGColorSpaceCreateDeviceRGB(),
        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        .draw(image, in: CGRect(x: 0, y: 0, width: width, height: height))
    }
    return (bytes, width, height)
  }

  /// The boxes in which a paragraph paints pure red or blue, line by line.
  private func red(_ name: String, blue: Bool = false) -> [CGRect] {
    let (ink, other) = blue ? (2, 0) : (0, 2)
    let (bytes, width, height) = pixels(view(name))
    return (0..<max(1, height / 88)).compactMap { line in
      var box = CGRect.null
      for y in line * 88..<min(height, line * 88 + 88) {
        for x in 0..<width where bytes[(y * width + x) * 4 + ink] > 200 {
          let at = (y * width + x) * 4
          guard bytes[at + 1] < 90, bytes[at + other] < 90 else { continue }
          box = box.union(CGRect(x: x, y: y, width: 1, height: 1))
        }
      }
      return box.isNull
        ? nil
        : CGRect(x: box.minX / 4, y: box.minY / 4, width: box.width / 4, height: box.height / 4)
    }
  }

  private func read() {
    let mono = UIFont.monospacedSystemFont(ofSize: 13, weight: .regular)
    let body = UIFont.systemFont(ofSize: 14)
    func width(_ text: String, _ font: UIFont) -> CGFloat {
      (text as NSString).size(withAttributes: [.font: font]).width
    }
    let (bare, room) = (label("bare").bounds, label("room").bounds)
    check(near(room.width, bare.width + 16), "\(room) is not 16 points wider than \(bare)")
    check(room.height == 22 && label("wrapped").bounds.height == 44, "lines of another height")
    for name in ["room", "wrapped", "cut", "outer"] {
      let text = label(name)
      let fit = text.sizeThatFits(CGSize(width: text.bounds.width, height: 1000))
      check(near(fit.height, text.bounds.height), "\(name) draws \(fit) in \(text.bounds)")
    }
    let (start, command) = (width("Run ", body), width("npm run check", mono))
    let outer = width("\u{1F469}\u{200D}\u{1F4BB} ", body)
    let painted: [(String, [(CGFloat, CGFloat)])] = [
      ("room", [(start, command + 16)]),
      // The command wraps, and its room stays at its two ends.
      ("wrapped", [(start, width("npm run", mono) + 6), (0, width("check", mono) + 10)]),
      ("outer", [(outer, command + 14)]),
    ]
    for (name, boxes) in painted {
      let found = red(name)
      check(
        found.count == boxes.count
          && zip(found, boxes).allSatisfy { near($0.minX, $1.0) && near($0.width, $1.1) },
        "\(name) paints \(found), not \(boxes)")
    }
    // A finger in the room of an element is on no character, and the text after it keeps its place.
    let after = start + command + 16 + width(" ", body)
    for (x, wanted) in [(start + 3, ",-1,-1"), (start + 8, ",4,5"), (after + 2, ",18,19")] {
      let range = characterRange(label("room"), CGPoint(x: x, y: 11))
      check(range == wanted, "the character at \(x) is \(range), not \(wanted)")
    }
    let cut = red("cut")
    check(
      cut.count == 1 && near(cut[0].minX, start) && cut[0].maxX > start + 60
        && cut[0].maxX <= 150 - width("\u{2026}", mono) + 1, "a cut line paints \(cut)")
    check(label("cut").bounds.height == 22, "a cut line wraps")
    for name in ["room", "wrapped", "cut", "grouped"] {
      let speech = label(name).accessibilityLabel
      check(speech == "Run npm run check now", "\(name) says \(speech ?? "nothing")")
    }
    // A symbol stands on the baseline of its line, in the pill of its element.
    let (icon, star, chip) = (label("icon"), view("star"), width("chip", body))
    let place = star.convert(star.bounds, to: icon)
    let baseline = letterBottom(icon, within: width("Uses", body))
    check(
      near(place.minX, width("Uses ", body) + 4) && near(place.width, 12)
        && abs(place.maxY - baseline) <= 0.5 && near(place.height, 10),
      "a symbol stands at \(place), and the letters on \(baseline)")
    let pill = red("icon")
    check(pill.count == 1 && near(pill[0].width, 4 + 12 + chip + 4), "its pill is \(pill)")
    check(
      icon.accessibilityLabel == "Uses Starchip now",
      "a symbol is \(icon.accessibilityLabel ?? "silent")")
    let (line, lost) = (label("cut"), view("lost"))
    let away = lost.convert(lost.bounds, to: line)
    check(!away.isEmpty && !away.intersects(line.bounds), "a cut symbol stands at \(away)")
    let copied = copy(view("group"))
    check(copied == "Run npm run check now", "a group copies \(copied ?? "nothing")")
    press("room") { self.press("wrapped") { self.press("cut") { self.select() } } }
  }

  /// A paragraph with elements is selected as one text, and its command still takes its press.
  private func select() {
    let text = label("selected")
    let words = "Run npm run check or npm run check"
    check(text.accessibilityLabel == words, "it says \(text.accessibilityLabel ?? "nothing")")
    let copied = copy(text)
    check(copied == words, "a paragraph copies \(copied ?? "nothing")")
    let hit = host?.window?.hitTest(text.convert(CGPoint(x: 4, y: 8), to: nil), with: nil)
    check(hit is UITextInput, "a finger on its words reaches \(String(describing: hit))")
    // A selectable text has the lines of a label with the same height.
    let lines = ["lines", "lines-selected"].map { rows(view($0)) }
    check(
      lines[0].count > 2 && lines[0].count == lines[1].count
        && zip(lines[0], lines[1]).allSatisfy(near), "the lines are at \(lines)")
    press("selected") { self.border() }
  }

  /// The border of an element stands around its padding, and a wrap leaves it open.
  private func border() {
    let (fills, edges) = (red("edged"), red("edged", blue: true))
    guard fills.count == 2, edges.count == 2 else {
      check(false, "a border in two lines paints \(edges) around \(fills)")
      return finish()
    }
    let open: [(left: CGFloat, right: CGFloat)] = [(2, 0), (0, 2)]
    for (line, sides) in open.enumerated() {
      let (fill, edge) = (fills[line], edges[line])
      let insets: [CGFloat] = [
        fill.minX - edge.minX - sides.left, edge.maxX - fill.maxX - sides.right,
        fill.minY - edge.minY - 2, edge.maxY - fill.maxY - 2,
      ]
      check(
        insets.allSatisfy { abs($0) <= 0.75 }, "line \(line) has the border \(edge) around \(fill)")
    }
    hover(edges)
  }

  /// A pointer over an element hands over its box in that line.
  private func hover(_ boxes: [CGRect]) {
    let text = label("edged")
    guard let host,
      let pointer = text.gestureRecognizers?.first(where: {
        $0 is UIHoverGestureRecognizer
      })
    else {
      check(false, "the paragraph hears no pointer")
      return finish()
    }
    // No test can place a pointer on an iPhone, so its two readings are written here.
    var (at, state) = (CGPoint.zero, UIGestureRecognizer.State.began)
    let place: @convention(block) (AnyObject, UIView?) -> CGPoint = { text.convert(at, to: $1) }
    let phase: @convention(block) (AnyObject) -> Int = { _ in state.rawValue }
    for (name, block, types) in [
      ("locationInView:", place as Any, "{CGPoint=dd}@:@"), ("state", phase as Any, "q@:"),
    ] {
      class_addMethod(
        type(of: pointer), NSSelectorFromString(name), imp_implementationWithBlock(block), types)
    }
    func move(_ point: CGPoint, _ next: UIGestureRecognizer.State) {
      (at, state) = (point, next)
      host.perform(NSSelectorFromString("runHoverChanged:"), with: pointer)
    }
    let star = view("star").frame
    func over() -> [String] { (label("over").text ?? "").components(separatedBy: ",") }
    let box = text.convert(boxes[1], to: host)
    for (x, hears) in [(boxes[1].midX, true), (boxes[1].maxX + 20, false)] {
      let point = text.convert(CGPoint(x: x, y: boxes[1].midY), to: nil)
      let hit = host.window?.hitTest(point, with: HoverSample())
      check((hit === text) == hears, "a pointer at \(x) reaches \(String(describing: hit))")
    }
    // The reader of a selectable box lies over its paragraphs, and leaves such an element free.
    let grouped = label("grouped")
    let word = CGPoint(x: grouped.bounds.maxX - 8, y: 11)
    let hit = host.window?.hitTest(grouped.convert(word, to: nil), with: HoverSample())
    check(hit === grouped, "a pointer in a selectable box reaches \(String(describing: hit))")
    move(CGPoint(x: boxes[1].midX, y: boxes[1].midY), .began)
    wait({ over().first == "true" }) {
      let found = over()
      let numbers = found.dropFirst().dropLast().compactMap { Double($0) }
      let wanted = [box.minX, box.minY, box.width, box.height]
      self.check(
        found.last == "mouse" && numbers.count == 4
          && zip(numbers, wanted).allSatisfy { self.near($0, $1) },
        "a pointer over \(box) says \(found)")
      move(CGPoint(x: 2, y: 11), .changed)
      self.wait({ over().first == "false" }) {
        self.check(over() == ["false", "0", "0", "0", "0", "mouse"], "it leaves with \(over())")
        // The pointer changed the color of the symbol, which keeps its place.
        let now = self.view("star").frame
        self.check(now == star, "a symbol with another color moves from \(star) to \(now)")
        self.finish()
      }
    }
  }

  /// The lowest ink of the letters in the first points of a line. It is the baseline when none of
  /// them goes below it.
  private func letterBottom(_ view: UIView, within limit: CGFloat) -> CGFloat {
    let (bytes, width, height) = pixels(view)
    let last = (0..<height).last { y in
      (0..<Int(limit * 4)).contains { bytes[(y * width + $0) * 4 + 3] > 128 }
    }
    return CGFloat((last ?? 0) + 1) / 4
  }

  /// Where each line of ink begins, in points from the top.
  private func rows(_ view: UIView) -> [CGFloat] {
    let (bytes, width, height) = pixels(view)
    let inked = (0..<height).map { y in
      (0..<width).contains { bytes[(y * width + $0) * 4 + 3] > 128 }
    }
    return inked.indices.filter { inked[$0] && ($0 == 0 || !inked[$0 - 1]) }.map { CGFloat($0) / 4 }
  }

  private func copy(_ owner: UIView) -> String? {
    guard let reader = owner.subviews.first(where: { $0 is UITextInput }) else { return nil }
    UIPasteboard.general.string = nil
    _ = (reader as? UITextInteractionDelegate)?.interactionShouldBegin?(
      UITextInteraction(for: .nonEditable), at: CGPoint(x: 4, y: 8))
    reader.selectAll(nil)
    reader.copy(nil)
    return UIPasteboard.general.string
  }

  /// Presses the command of a paragraph in its room, where a finger finds it.
  private func press(_ name: String, _ next: @escaping () -> Void) {
    let text = label(name)
    text.layoutIfNeeded()
    guard let control = text.subviews.lazy.compactMap({ $0 as? InlineControl }).first,
      let window = host?.window, let box = control.fragments.first
    else {
      check(false, "\(name) has nothing to press")
      return next()
    }
    let before = Int(label("presses").text ?? "") ?? 0
    for (x, hits) in [(box.minX + 2, true), (box.midX, true), (box.minX - 4, false)] {
      let hit = window.hitTest(
        control.convert(CGPoint(x: x, y: box.midY), to: window), with: nil)
      check((hit === control) == hits, "\(name) at \(x) of \(box) hits \(String(describing: hit))")
    }
    control.sendActions(for: .touchUpInside)
    wait({ self.label("presses").text == String(before + 1) }) {
      self.check(self.label("presses").text == String(before + 1), "\(name) takes no press")
      next()
    }
  }

  private func wait(
    _ ready: @escaping () -> Bool, _ attempts: Int = 80, _ next: @escaping () -> Void
  ) {
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
      if attempts == 0 || self.host?.acknowledgement == nil && ready() { return next() }
      self.wait(ready, attempts - 1, next)
    }
  }

  private func finish() {
    let path = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
      .appendingPathComponent("runs.json")
    try! JSONSerialization.data(withJSONObject: ["failures": failures]).write(
      to: path, options: .atomic)
  }
}
