/// Compares the size of each shrunk paragraph with the largest size at which Core Text's lines fit
/// its box.
extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fatalError("wrong session")
    }
    func view(_ name: String) -> SceneTextView? {
      host.testIds.first { $0.value == name }.flatMap { host.views[$0.key] as? SceneTextView }
    }
    func until(_ label: String, _ ready: () -> Bool) {
      let limit = Date().addingTimeInterval(8)
      while !ready() {
        if Date() > limit { fatalError("waiting for \(label)") }
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.02))
      }
    }
    func press(_ name: String) {
      let id = host.testIds.first { $0.value == name }!.key
      guard host.performAccessiblePress(id) else { fatalError("press \(name)") }
    }
    /// The count of the lines and their height, at a width.
    func lines(_ text: NSAttributedString, _ width: CGFloat) -> (count: Int, height: CGFloat) {
      let path = CGPath(rect: CGRect(x: 0, y: 0, width: width, height: 10_000), transform: nil)
      let setter = CTFramesetterCreateWithAttributedString(text)
      let frame = CTFramesetterCreateFrame(setter, CFRange(), path, nil)
      let all = CTFrameGetLines(frame) as! [CTLine]
      let height = all.reduce(0) { sum, line in
        var (up, down, gap): (CGFloat, CGFloat, CGFloat) = (0, 0, 0)
        CTLineGetTypographicBounds(line, &up, &down, &gap)
        return sum + up + down + gap
      }
      return (all.count, height)
    }
    func fits(_ label: MacLabel, _ size: CGFloat, _ width: CGFloat, _ height: CGFloat) -> Bool {
      let font = NSFont(descriptor: label.font.fontDescriptor, size: size)!
      let text = NSAttributedString(string: label.text, attributes: [.font: font])
      let found = lines(text, width)
      // Core Text breaks Japanese between characters, and other text at its spaces.
      let latin = label.text.unicodeScalars.allSatisfy { $0.value < 0x250 }
      let words = latin ? label.text.split(whereSeparator: \.isWhitespace) : []
      let widest = words.map { ($0 as NSString).size(withAttributes: [.font: font]).width }.max()
      return (label.clamp == 0 || found.count <= label.clamp) && found.height <= height + 0.5
        && (widest ?? 0) <= width
    }
    func fit(_ name: String, own: CGFloat, least: CGFloat, height: CGFloat = 10_000) -> CGFloat {
      guard let view = view(name), let label = view.label else { fatalError("no text \(name)") }
      let (size, width) = (label.font.pointSize, view.bounds.width)
      guard size >= least, size <= own, view.bounds.height <= height + 0.5 else {
        fatalError("\(name) has the size \(size) in \(view.bounds)")
      }
      guard size == least || fits(label, size, width, height) else {
        fatalError("\(name) is cut off at \(size) in \(view.bounds)")
      }
      guard size == own || !fits(label, min(own, size + 0.5), width, height) else {
        fatalError("\(name) has \(size) and fits at \(size + 0.5) in \(view.bounds)")
      }
      return size
    }

    until("mount") { view("live")?.label != nil }
    window.layoutIfNeeded()
    for text in 0..<10 {
      for width in [120, 200] {
        _ = fit("t\(text)-\(width)", own: 28, least: 7)
        _ = fit("h\(text)-\(width)", own: 28, least: 7, height: 60)
      }
    }
    _ = fit("column", own: 32, least: 8, height: 80)
    let first = fit("live", own: 24, least: 6)

    // The elements of a paragraph shrink by its share, and all of them stay in sight.
    let paragraph = view("runs")!
    let text = paragraph.readerText(paragraph.label!)
    var found: [CGFloat] = []
    text.enumerateAttribute(.font, in: NSRange(location: 0, length: text.length)) { font, _, _ in
      found.append((font as? NSFont)?.pointSize ?? 0)
    }
    guard found.count == 3, found[0] == found[2], found[0] < 24,
      abs(found[1] / found[0] - 1.5) < 0.01
    else { fatalError("the elements have the sizes \(found)") }
    let shown = lines(text, paragraph.bounds.width)
    guard shown.count <= 2, shown.height <= paragraph.bounds.height + 1 else {
      fatalError("\(shown) is cut off in \(paragraph.bounds)")
    }

    press("box")
    until("a narrow box") { view("live")?.bounds.width == 140 }
    guard fit("live", own: 24, least: 6) < first else { fatalError("a narrow box keeps \(first)") }
    press("words")
    until("a short text") { view("live")?.label?.text == "Short" }
    guard fit("live", own: 24, least: 6) == 24 else { fatalError("a short text stays small") }
  }
}
