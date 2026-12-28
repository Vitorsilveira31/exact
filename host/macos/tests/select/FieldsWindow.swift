extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let window, let host = sessionView else { fatalError("missing window") }
    // Core on a worker sends the first frame later.
    let limit = Date(timeIntervalSinceNow: 10)
    while host.nodeByTestId("bare-area") == nil, Date() < limit {
      _ = RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
    }
    window.layoutIfNeeded()
    func view(_ name: String) -> NSView {
      guard let id = host.nodeByTestId(name), let view = host.views[id] else {
        fatalError("missing \(name)")
      }
      return view
    }
    var failures: [String] = []
    func check(_ holds: Bool, _ message: @autoclosure () -> String) {
      if !holds { failures.append(message()) }
    }
    func close(_ a: CGFloat, _ b: CGFloat) -> Bool { abs(a - b) < 0.01 }

    // The text that a person edits stays inside the border.
    func edit(_ name: String, _ field: NSTextField) {
      check(field.isBezeled, "\(name) lost the system's border")
      check(window.makeFirstResponder(field), "\(name) took no focus")
      guard let editor = field.currentEditor(), let clip = editor.superview as? NSClipView,
        let font = field.font
      else { return check(false, "\(name) has no editor") }
      editor.selectAll(nil)
      let line = NSLayoutManager().defaultLineHeight(for: font)
      check(
        clip.frame.height >= line && field.bounds.insetBy(dx: 0, dy: 1).contains(clip.frame),
        "\(name) shows \(clip.frame) of a line of \(line) in \(field.bounds)")
    }

    // A field with the system's border has the height that AppKit asks for.
    for name in [
      "text", "password", "search", "number", "email", "small", "medium", "large", "code",
      "short-line", "beside",
    ] {
      let field = view(name) as! NSTextField
      let need = field.intrinsicContentSize.height
      check(close(field.frame.height, need), "\(name) is \(field.frame.height) high, not \(need)")
      edit(name, field)
    }
    for name in ["padded", "left", "top", "bottom"] { edit(name, view(name) as! NSTextField) }
    // What an author sets keeps its meaning.
    let line = CGFloat(16)
    for (name, height) in [
      ("fixed", 20), ("tall-line", 40), ("bare", line), ("bordered", line + 2),
      ("padded", line + 16), ("left", line + 8), ("top", line + 8), ("bottom", line + 16),
    ] {
      let got = view(name).frame.height
      check(close(got, height), "\(name) is \(got) high, not \(height)")
    }
    // The text beside a field stands on its baseline.
    let beside = view("beside") as! NSTextField
    let field = beside.convert(NSPoint(x: 0, y: beside.firstBaselineOffsetFromTop), to: host).y
    let label = view("beside-text").convert(NSPoint.zero, to: host).y
    let text = label + NSFont.systemFont(ofSize: 13).ascender
    check(abs(field - text) <= 1, "the field stands at \(field), its text at \(text)")
    // Each row of a text area fits without scrolling.
    for (name, rows) in [
      ("area", 2), ("rows", 5), ("large-area", 2), ("padded-area", 2), ("left-area", 2),
      ("thin-area", 2), ("top-area", 2),
    ] {
      let scroll = view(name) as! SceneTextAreaScroll
      let content = scroll.textArea.frame.height
      let (shown, all) = (scroll.contentView.bounds.height, scroll.frame.height)
      check(content <= shown + 0.01, "\(name) shows \(shown) of the \(content) of \(rows) rows")
      check(all - shown < 3, "\(name) is \(all) high for \(shown)")
    }
    for (name, height) in [
      ("bare-area", 2 * line), ("padded-area", 2 * line + 16), ("left-area", 2 * line + 14),
      ("thin-area", 2 * line + 14), ("top-area", 2 * line + 11),
    ] {
      let got = view(name).frame.height
      check(close(got, height), "\(name) is \(got) high, not \(height)")
    }
    // A side whose padding is below one point keeps the inset of a text area without a padding.
    let inset = (view("area") as! SceneTextAreaScroll).textArea.textContainerInset.height
    for name in ["left-area", "thin-area"] {
      let above = (view(name) as! SceneTextAreaScroll).textArea.textContainerOrigin.y
      check(close(above, inset), "\(name) starts its text at \(above)")
    }
    guard failures.isEmpty else {
      FileHandle.standardError.write(Data((failures.joined(separator: "\n") + "\n").utf8))
      exit(1)
    }
  }
}
