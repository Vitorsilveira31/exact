import AppKit

enum CheckLaunch: ExactLaunchPart {
  static func launch() throws -> () -> Void {
    Task { @MainActor in await check() }
    return {}
  }
}

@MainActor private func check() async {
  func require(_ holds: Bool, _ what: String = "", line: Int = #line) {
    if holds { return }
    fputs("line \(line): \(what)\n", stderr)
    exit(1)
  }
  func until(_ what: String, line: Int = #line, _ ready: () -> Bool) async {
    let deadline = Date(timeIntervalSinceNow: 10)
    while !ready() {
      require(Date() < deadline, "waited for \(what): \(NSApp.windows)", line: line)
      try? await Task.sleep(nanoseconds: 5_000_000)
    }
  }
  func pages() -> [ExactWindow] {
    NSApp.windows.compactMap { $0 as? ExactWindow }.filter {
      $0.isVisible && $0.sessionView?.testIds.values.contains("settings") == true
    }
  }
  func others() -> [NSWindow] {
    NSApp.windows.filter { $0.isVisible && !($0 is ExactWindow) && $0.canBecomeMain }
  }
  func key(_ text: String) -> Bool {
    let event = NSEvent.keyEvent(
      with: .keyDown, location: .zero, modifierFlags: .command, timestamp: 0, windowNumber: 0,
      context: nil, characters: text, charactersIgnoringModifiers: text, isARepeat: false,
      keyCode: 0)!
    return NSApp.mainMenu!.performKeyEquivalent(with: event)
  }
  func focus(_ window: NSWindow) async {
    window.makeKeyAndOrderFront(nil)
    if !window.isKeyWindow { window.becomeKey() }
    await until("one Settings item") { items() == 1 }
  }
  func items() -> Int {
    NSApp.mainMenu!.items[0].submenu!.items.filter { $0.keyEquivalent == "," }.count
  }

  await until("the first window") { pages().count == 1 }
  let opensDocument = ProcessInfo.processInfo.arguments.contains("-NSOpen")
  if opensDocument { await until("the document") { others().count == 1 } }
  let document = others()
  let first = pages()[0]
  await focus(first)
  let host = first.sessionView!
  let another = host.testIds.first { $0.value == "another" }!.key
  require(host.performAccessiblePress(another), "New window was refused")
  await until("a second window") { pages().count == 2 }
  let second = pages().first { $0 !== first }!

  func settings() -> [NSWindow] { others().filter { !document.contains($0) } }
  require(settings().isEmpty, "Settings opened by itself")
  await focus(first)
  require(key(","), "Settings has no key")
  await until("the settings window") { settings().count == 1 }
  let shown = settings()[0]
  for window in [second, first] {
    await focus(window)
    require(
      NSApp.orderedWindows.firstIndex(of: window)! < NSApp.orderedWindows.firstIndex(of: shown)!)
    require(key(","), "Settings has no key")
    await until("the same settings window in front") {
      NSApp.orderedWindows.firstIndex(of: shown)! < NSApp.orderedWindows.firstIndex(of: window)!
    }
    require(settings() == [shown], "\(settings())")
  }
  shown.close()
  await until("the settings window to close") { settings().isEmpty }
  await focus(second)
  require(key(","), "Settings has no key")
  await until("the settings window again") { settings() == [shown] }

  first.close()
  shown.close()
  await until("one window") { pages() == [second] && settings().isEmpty }
  await focus(second)
  require(key(","), "Settings has no key")
  await until("settings without the first window") { settings() == [shown] }
  exit(0)
}
