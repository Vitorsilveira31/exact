// Keep the general pasteboard out of the exercise.
final class SheetEditor: SceneTextAreaView {
  override func pasteAsPlainText(_ sender: Any?) {
    insertText("plain", replacementRange: selectedRange())
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    func fail(_ message: String) -> Never {
      FileHandle.standardError.write(Data((message + "\n").utf8))
      fatalError(message)
    }
    func check(_ ok: Bool, _ message: String = "", line: Int = #line) {
      if !ok { fail("line \(line) \(message)") }
    }
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker else {
      fail("missing window or wrong owner")
    }
    window.becomeKey()
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func view(_ name: String) -> NSView? { find(name).flatMap { host.views[$0] } }
    func until(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fail("waiting for \(label)") }
        RunLoop.main.run(mode: .default, before: deadline)
      }
    }
    func press(_ name: String) { check(host.performAccessiblePress(find(name)!)) }
    func key(_ window: NSWindow, _ text: String, _ code: UInt16, _ flags: NSEvent.ModifierFlags)
      -> NSEvent
    {
      NSEvent.keyEvent(
        with: .keyDown, location: .zero, modifierFlags: flags,
        timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
        context: nil, characters: text, charactersIgnoringModifiers: text, isARepeat: false,
        keyCode: code)!
    }
    until("document") { view("draft")?.window === window }
    let draft = (view("draft") as! SceneTextAreaScroll).textArea
    let opener = view("open")!
    func open() {
      check(window.makeFirstResponder(opener))
      press("open")
      until("picker") {
        view("finish")?.window?.sheetParent === window && !host.routeSheets.probePending
      }
    }
    func closed() {
      until("closed") { host.routeSheets.front == nil && !host.routeSheets.transitioning }
    }
    open()
    let sheet = host.routeSheets.front!
    let editor = (view("search") as! SceneTextAreaScroll).textArea
    check(sheet.makeFirstResponder(editor))
    editor.selectAll(nil)
    NotificationCenter.default.post(name: NSWindow.didBecomeKeyNotification, object: sheet)
    let paste = key(sheet, "V", 9, [.command, .shift])
    check(sheet.performKeyEquivalent(with: paste))
    func count() -> String? { find("commands").flatMap { host.snapshot?.text($0) } }
    until("menu or paste") { count() != "Commands 0" || editor.string != "test" }
    check(count() == "Commands 1" && editor.string == "test", "expected the menu command")
    editor.selectAll(nil)
    check(sheet.performKeyEquivalent(with: paste))
    check(editor.string == "plain" && count() == "Commands 1", "expected plain paste")
    press("cancel")
    closed()
    check(window.firstResponder === opener, "no return to opener")
    for (action, replacement, code) in [
      ("finish", "X", UInt16(7)), ("finish", "Y", 16), ("rangeFirst", "Z", 6),
    ] {
      open()
      press(action)
      closed()
      window.sendEvent(key(window, replacement, code, .shift))
      check(
        window.firstResponder === draft && draft.string == "A\(replacement)B",
        "after return \(draft.string), opener \(window.firstResponder === opener)")
    }
    open()
    press("all")
    closed()
    check(
      window.firstResponder === draft && draft.selectedRange() == NSRange(location: 0, length: 3))
    if !expectsWorker {
      for target in [view("remove"), nil, host, opener] {
        open()
        if target === opener { check(window.makeFirstResponder(view("remove"))) }
        press("finish")
        check(host.routeSheets.transitioning)
        check(window.makeFirstResponder(target))
        let chosen = window.firstResponder
        closed()
        check(window.firstResponder === chosen, "overrode a later focus change")
      }
      open()
      press("finish")
      check(host.routeSheets.transitioning)
      press("remove")
      check(find("draft") == nil)
      closed()
      check(window.firstResponder === opener, "focused a removed target")
    }
  }
}
