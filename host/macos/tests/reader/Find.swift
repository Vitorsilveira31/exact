import AppKit
import WebKit

/// Find in a document without scripts, as a person uses it: with keys and the bar's own controls.
@main
struct ReaderFindWindow {
  @MainActor static func main() {
    NSApplication.shared.setActivationPolicy(.accessory)
    UserDefaults.standard.register(defaults: ["NSApplicationCrashOnExceptions": true])
    Task {
      await check()
      exit(0)
    }
    NSApplication.shared.run()
  }

  @MainActor static func check() async {
    let window = NSWindow(
      contentRect: NSRect(x: 100, y: 100, width: 400, height: 300), styleMask: [.titled],
      backing: .buffered, defer: false)
    let reader = FindReader(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    window.contentView = reader
    window.makeKeyAndOrderFront(nil)

    func present(_ html: String, _ resource: UInt32) {
      reader.present(
        session: 1, node: 1, generation: 1, document: resource,
        source: "data:text/html;base64," + Data(html.utf8).base64EncodedString(), width: 400,
        policy: { true }, resized: { _, _ in true },
        csp: CommandLine.arguments[1], rules: CommandLine.arguments[2])
    }
    /// The selected text, its paragraph and whether it is in view.
    func state() async -> [String] {
      let read = """
        const chosen = getSelection();
        if (chosen.isCollapsed) return ["", "", ""];
        const range = chosen.getRangeAt(0), box = range.getBoundingClientRect();
        return [String(chosen), range.startContainer.parentElement.closest("p").id,
          box.top >= 0 && box.bottom <= innerHeight ? "in view" : "out of view"];
        """
      let value = try? await reader.content?.callAsyncJavaScript(
        read, arguments: [:], in: nil, contentWorld: .world(name: "test"))
      return value as? [String] ?? []
    }
    func expect(_ step: String, _ done: () async -> Bool) async {
      for _ in 0..<500 {
        if await done() { return }
        try? await Task.sleep(nanoseconds: 10_000_000)
      }
      let now = await state()
      fatalError("\(step): \(now), bar \(reader.isFindBarVisible)")
    }
    func shown(_ id: String) async -> Bool {
      var now = await state()
      if !now.isEmpty { now[0] = now[0].replacingOccurrences(of: "\u{ad}", with: "") }
      return now == ["old harbour", id, "in view"]
    }
    func shows(_ id: String, _ step: String) async {
      await expect(step) { await shown(id) }
    }
    /// The bar is above the document and has the focus.
    func opens() async {
      await expect("the bar opens") {
        guard reader.isFindBarVisible, let bar = reader.findBarView,
          let focus = window.firstResponder as? NSView
        else { return false }
        return focus.isDescendant(of: bar) && bar.frame.maxY == 300
          && reader.content!.frame.maxY == bar.frame.minY
      }
    }
    func key(_ text: String, _ code: UInt16 = 0, _ flags: NSEvent.ModifierFlags = []) {
      for type in [NSEvent.EventType.keyDown, .keyUp] {
        let event = NSEvent.keyEvent(
          with: type, location: .zero, modifierFlags: flags, timestamp: 0,
          windowNumber: window.windowNumber, context: nil, characters: text,
          charactersIgnoringModifiers: text, isARepeat: false, keyCode: code)!
        if flags.contains(.command) && window.performKeyEquivalent(with: event) { return }
        window.sendEvent(event)
      }
    }
    func bar<T: NSView>(_ type: T.Type, in view: NSView? = nil) -> [T] {
      guard let view = view ?? reader.findBarView else { return [] }
      return (view as? T).map { [$0] } ?? view.subviews.flatMap { bar(type, in: $0) }
    }

    let lines = (0..<60).map { "<p>Line \($0) of the chapter</p>" }.joined(separator: "\n")
    let chapter =
      "<style>i { display: none }</style>" + lines
      + "<p id=one>The old\n    <b> har</b>bo\u{ad}ur wall</p><p>The old </p><p>harbour</p>"
      + "<p><i>The old harbour</i></p>" + lines + "<p id=two>The old harbour gate</p>" + lines
      + "<p id=three>\(String(repeating: "A long paragraph. ", count: 200))The old harbour light</p>"
    present(chapter, 1)
    // One action can show the document and open Find.
    reader.openFind()
    await opens()
    precondition(reader.content?.allowsLinkPreview == false)
    precondition(bar(NSButton.self).filter { !$0.isHidden }.count == 1, "only Done, no Replace")
    for letter in "old harbour" { key(String(letter)) }
    await shows("one", "typing finds the first match")
    key("\r", 36)
    await shows("two", "Return finds the second match")
    let done = bar(NSButton.self).first { !$0.isHidden }!
    done.sendAction(done.action, to: done.target)
    await expect("the bar closes") {
      !reader.isFindBarVisible && reader.content!.frame.height == 300
    }
    await shows("two", "the document stays at the match")

    // The focus is in the document now.
    key("f", 3, .command)
    await opens()
    await shows("two", "the match stays selected")
    key("g", 5, .command)
    await shows("three", "Command-G goes on from the match")
    key("g", 5, [.command, .shift])
    await shows("two", "Shift-Command-G goes back")

    present("<p id=other>Another old harbour</p>", 2)
    precondition(!reader.isFindBarVisible)
    await expect("the next chapter") { !reader.isLoading }
    let field = NSTextField(frame: .zero)
    reader.superview!.addSubview(field)
    window.makeFirstResponder(field)
    key("f", 3, .command)
    try? await Task.sleep(nanoseconds: 300_000_000)
    precondition(!reader.isFindBarVisible, "Command-F belongs to the view with the focus")
    reader.openFind()
    await opens()
    await expect("the last search in the next chapter") {
      // AppKit drops the key while it still reads the text of a bar that has just opened.
      key("\r", 36)
      return await shown("other")
    }

    // A reader as high as its document scrolls with the page around it.
    final class Page: NSView { override var isFlipped: Bool { true } }
    let page = Page(frame: NSRect(x: 0, y: 0, width: 400, height: 12_000))
    let scroller = NSScrollView(frame: NSRect(x: 0, y: 0, width: 400, height: 300))
    scroller.documentView = page
    window.contentView = scroller
    reader.frame = page.bounds
    page.addSubview(reader)
    present(chapter, 3)
    reader.openFind()
    await expect("the bar of the tall reader") { reader.isFindBarVisible }
    await expect("the page scrolls to the match") {
      key("\r", 36)
      let top = try? await reader.content!.callAsyncJavaScript(
        "return getSelection().getRangeAt(0).getBoundingClientRect().top", arguments: [:], in: nil,
        contentWorld: .world(name: "test"))
      guard let top = top as? Double else { return false }
      let line = NSRect(x: 0, y: top + reader.content!.frame.minY.magnitude, width: 1, height: 1)
      return top > 1000 && page.visibleRect.insetBy(dx: 0, dy: -60).contains(line)
    }
  }
}
