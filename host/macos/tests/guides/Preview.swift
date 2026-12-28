import AppKit
import QuickLookUI

enum CheckLaunch: ExactLaunchPart {
  static func launch() throws -> () -> Void {
    Task { @MainActor in await check() }
    return {}
  }
}

/// Quick Look looks for its controller from the main window, which an app behind others lacks.
extension NSApplication {
  @objc fileprivate var fixtureMain: NSWindow? {
    windows.lazy.compactMap { $0 as? ExactWindow }.first { $0.isVisible }
  }
}

@MainActor private func check() async {
  func require(_ holds: Bool, _ what: String = "", line: Int = #line) {
    if holds { return }
    fputs("line \(line): \(what)\n", stderr)
    exit(1)
  }
  func until(_ what: String, line: Int = #line, _ ready: () -> Bool) async {
    let deadline = Date(timeIntervalSinceNow: 5)
    while !ready() {
      require(Date() < deadline, "waited for \(what)", line: line)
      try? await Task.sleep(nanoseconds: 5_000_000)
    }
  }
  method_setImplementation(
    class_getInstanceMethod(
      NSApplication.self, #selector(getter: NSApplication.mainWindow))!,
    method_getImplementation(
      class_getInstanceMethod(
        NSApplication.self, #selector(getter: NSApplication.fixtureMain))!))

  func find(_ id: String) -> UInt32? {
    (NSApp.fixtureMain as? ExactWindow)?.sessionView?.testIds.first { $0.value == id }?.key
  }
  await until("the page") { find("budget") != nil }
  let window = NSApp.fixtureMain as! ExactWindow
  let host = window.sessionView!
  func selected(_ id: String) -> Bool {
    (find(id).flatMap { host.views[$0] } as? SceneControlView)?.isAccessibilitySelected() == true
  }
  func press(_ key: String, _ code: UInt16, in target: NSWindow) {
    for type in [NSEvent.EventType.keyDown, .keyUp] {
      target.sendEvent(
        NSEvent.keyEvent(
          with: type, location: .zero, modifierFlags: [],
          timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: target.windowNumber,
          context: nil, characters: key, charactersIgnoringModifiers: key, isARepeat: false,
          keyCode: code)!)
    }
  }
  let (space, up, down, escape) = (" ", "\u{F700}", "\u{F701}", "\u{1B}")

  // Space in the search field is text.
  let search = host.views[find("search")!]!
  let field =
    search as? NSTextField ?? search.subviews.lazy.compactMap { $0 as? NSTextField }.first!
  require(window.makeFirstResponder(field), "the search field took no focus")
  press(space, 49, in: window)
  await until("a space in the field") { field.stringValue == space }
  await until("the filtered list") { find("budget") == nil }
  press("\u{7F}", 51, in: window)
  await until("the whole list") { find("budget") != nil }
  require(!QLPreviewPanel.sharedPreviewPanelExists(), "Space in the field opened a preview")

  // A click selects a row and gives the list the keys. Space opens the preview.
  let row = host.views[find("budget")!] as! SceneControlView
  let point = row.convert(NSPoint(x: row.bounds.midX, y: row.bounds.midY), to: nil)
  for type in [NSEvent.EventType.leftMouseDown, .leftMouseUp] {
    let event = NSEvent.mouseEvent(
      with: type, location: point, modifierFlags: [],
      timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
      context: nil, eventNumber: 1, clickCount: 1, pressure: 0)!
    if type == .leftMouseDown { row.mouseDown(with: event) } else { row.mouseUp(with: event) }
  }
  await until("a selected row") { selected("budget") }
  let list = window.firstResponder
  require(list is FlippedDocumentView, "the focus is on \(String(describing: list))")
  press(space, 49, in: window)
  await until("the panel") { QLPreviewPanel.sharedPreviewPanelExists() }
  let panel = QLPreviewPanel.shared()!
  func shows(_ id: String) -> Bool {
    panel.isVisible
      && panel.currentPreviewItem?.previewItemURL?.lastPathComponent == "\(id).txt"
  }
  await until("the first document") { shows("budget") }

  // The panel has the keys. Its arrows move the selection and the preview follows.
  press(down, 125, in: panel)
  await until("the next row") { selected("minutes") && !selected("budget") }
  await until("the next document") { shows("minutes") }
  press(up, 126, in: panel)
  await until("the first document again") { selected("budget") && shows("budget") }

  // Quick Look ignores a key while it changes its document.
  func dismiss(_ key: String, _ code: UInt16) async {
    var next = Date()
    await until("\(code) to close the panel") {
      if Date() > next && panel.isVisible {
        press(key, code, in: panel)
        next = Date(timeIntervalSinceNow: 0.5)
      }
      return !panel.isVisible
    }
  }

  // Escape and Space close it, and the list goes on from the same row.
  await dismiss(escape, 53)
  require(selected("budget") && window.firstResponder === list)
  press(space, 49, in: window)
  await until("the panel again") { shows("budget") }
  await dismiss(space, 49)
  press(down, 125, in: window)
  await until("a row without the panel") { selected("minutes") }
  require(!panel.isVisible && window.firstResponder === list)

  // Two arrows at once end at the last one, whose file is missing.
  press(space, 49, in: window)
  await until("the second document") { shows("minutes") }
  press(up, 126, in: panel)
  press(down, 125, in: panel)
  press(down, 125, in: panel)
  await until("the failure") { selected("letter") && find("failed") != nil }
  press(up, 126, in: panel)
  await until("the document before it") { shows("minutes") && find("failed") == nil }

  // The window goes while the panel is open. The other window keeps the app running.
  let other = NSWindow(
    contentRect: NSRect(x: 0, y: 0, width: 80, height: 80), styleMask: .titled, backing: .buffered,
    defer: false)
  other.isReleasedWhenClosed = false
  other.orderFront(nil)
  let before = window.nextResponder
  require(before === panel.currentController as? NSResponder, "the window has no controller")
  window.close()
  await until("the panel to close with its window") { !panel.isVisible }
  require(
    panel.dataSource == nil && panel.delegate == nil && panel.currentController == nil,
    "the panel kept its controller")
  require(window.nextResponder !== before, "the window kept the responder")
  exit(0)
}
