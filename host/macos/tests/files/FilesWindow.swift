import UniformTypeIdentifiers

extension NSOpenPanel {
  @MainActor static var chosen: [URL] = []
  @objc var fixtureURLs: [URL] { Self.chosen }
}

extension FileManager {
  static let copyStarted = DispatchSemaphore(value: 0)
  static let copyMayEnd = DispatchSemaphore(value: 0)
  @objc func fixtureCopy(at source: URL, to target: URL) throws {
    if Thread.isMainThread { fatalError("copied a file on the main thread") }
    try fixtureCopy(at: source, to: target)
    guard source.lastPathComponent == "held.txt" else { return }
    Self.copyStarted.signal()
    Self.copyMayEnd.wait()
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    method_exchangeImplementations(
      class_getInstanceMethod(
        FileManager.self,
        #selector(FileManager.copyItem(at:to:) as (FileManager) -> (URL, URL) throws -> Void))!,
      class_getInstanceMethod(FileManager.self, #selector(FileManager.fixtureCopy(at:to:)))!)
    method_setImplementation(
      class_getInstanceMethod(NSOpenPanel.self, #selector(getter: NSOpenPanel.urls))!,
      method_getImplementation(
        class_getInstanceMethod(NSOpenPanel.self, #selector(getter: NSOpenPanel.fixtureURLs))!))

    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView, macCoreOffMain == expectsWorker,
      let windows = windowRegistryStorage as? MacWindowRegistry
    else { fatalError("missing window or wrong owner") }
    func check(_ held: Bool, _ what: String = "", line: Int = #line) {
      if !held { fatalError("line \(line) \(what), log \(text("log"))") }
    }
    func find(_ name: String) -> UInt32? { host.testIds.first { $0.value == name }?.key }
    func text(_ name: String) -> String { find(name).flatMap { host.snapshot?.text($0) } ?? "" }
    func settle(_ label: String, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(10)
      while !ready() {
        if Date() > deadline { fatalError("\(label), log \(text("log"))") }
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.01))
      }
    }
    settle("missing inputs") { find("unheard") != nil }
    window.makeKeyAndOrderFront(nil)
    let manager = FileManager.default
    let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try! manager.createDirectory(at: folder, withIntermediateDirectories: true)
    defer { try? manager.removeItem(at: folder) }
    let sources = ["été 50%.txt", "b.png", "held.txt"].map(folder.appendingPathComponent)
    for (index, url) in sources.enumerated() {
      try! Data(repeating: 97, count: index + 3).write(to: url)
    }
    let picked = manager.temporaryDirectory
      .appendingPathComponent(Bundle.main.bundleIdentifier!).appendingPathComponent("picked")
    try? manager.removeItem(at: picked)
    func copies() -> Int { (try? manager.contentsOfDirectory(atPath: picked.path))?.count ?? 0 }
    func input(_ name: String) -> MacFilePicker { host.views[find(name)!] as! MacFilePicker }
    func open(_ name: String) -> NSOpenPanel {
      input(name).performClick(nil)
      settle("no panel for \(name)") { window.attachedSheet is NSOpenPanel }
      return window.attachedSheet as! NSOpenPanel
    }
    func answer(_ panel: NSOpenPanel, _ urls: [URL]) {
      NSOpenPanel.chosen = urls
      window.endSheet(panel, returnCode: urls.isEmpty ? .cancel : .OK)
      settle("the panel stayed") { window.attachedSheet == nil }
    }
    func press(_ name: String) {
      check(host.performAccessiblePress(find(name)!))
    }
    var log = ""
    func logs(_ entry: String) {
      log += entry
      settle("expected \(log)") { text("log") == log }
    }

    let attach = input("attach")
    check(attach.title == "Attach" && attach.isEnabled)
    check(attach.cell?.accessibilityRole() == .button)
    check(attach.cell?.accessibilityLabel() == "Attach")
    let first = open("attach")
    check(first.sheetParent === window && first.allowsMultipleSelection)
    check(first.canChooseFiles && !first.canChooseDirectories)
    check(first.allowedContentTypes == [.plainText, .png])
    check(first.identifier?.rawValue == "attachments")
    attach.performClick(nil)
    input("unheard").performClick(nil)
    check(window.attachedSheet === first && window.sheets == [first], "a second panel")

    // Both events carry the files in the order of the panel, and the app can read the copies.
    answer(first, Array(sources.prefix(2)))
    logs("[été 50%.txt,b.png text/plain 3 image/png 4]")
    let paths = host.testIds.values.filter { $0.hasPrefix("file ") }.map { $0.dropFirst(5) }
      .sorted()
    let bytes = paths.map { path in
      check(path.hasPrefix("app:/tmp/picked/"), "\(path)")
      return manager.contents(
        atPath: picked.appendingPathComponent(String(path.dropFirst("app:/tmp/picked/".count))).path
      )
    }
    check(bytes == [Data("aaa".utf8), Data("aaaa".utf8)] && copies() == 1)

    // A cancelled panel says so and leaves the selection.
    answer(open("attach"), [])
    logs("[cancel]")
    check(copies() == 1)

    // Without `accept` and `multiple` the panel offers every file and takes one.
    let unheard = open("unheard")
    check(!unheard.allowsMultipleSelection && unheard.allowedContentTypes == [.data])
    check(unheard.identifier == nil)
    answer(unheard, [sources[0]])
    settle("no second copy") { input("unheard").panel == nil && copies() == 2 }

    // Two windows pick at the same time, and each page gets its own files.
    press("second")
    func beside() -> SessionView? { windows.findWindow(sessionId: 2, targetId: nil)?.sessionView }
    func node(_ name: String) -> UInt32? { beside()?.testIds.first { $0.value == name }?.key }
    settle("no second window") { node("attach") != nil }
    let second = beside()!
    second.window!.makeKeyAndOrderFront(nil)
    let waiting = open("attach")
    (second.views[node("attach")!] as! MacFilePicker).performClick(nil)
    settle("no panel in the second window") { second.window?.attachedSheet is NSOpenPanel }
    check(window.attachedSheet === waiting)
    NSOpenPanel.chosen = [sources[1]]
    second.window!.endSheet(second.window!.attachedSheet!, returnCode: .OK)
    settle("nothing in the second window") {
      second.snapshot?.text(node("log")!) == "[b.png image/png 4]"
    }
    check(window.attachedSheet === waiting && text("log") == log && copies() == 3)
    answer(waiting, [])
    logs("[cancel]")
    check(second.snapshot?.text(node("log")!) == "[b.png image/png 4]")
    second.window!.close()
    settle("kept the copies of the second window") { copies() == 2 }

    // A failed second read leaves the old selection intact. Retry below.
    answer(open("attach"), [sources[0], folder.appendingPathComponent("missing.txt")])
    logs("[copy-failed]")
    check(window.attachedSheet == nil && attach.title == "Attach" && copies() == 2)
    check(paths.allSatisfy { host.testIds.values.contains("file " + String($0)) })

    // An input without an error action still shows the alert.
    answer(open("unheard"), [folder])
    settle("no message") { window.attachedSheet != nil }
    check(!(window.attachedSheet is NSOpenPanel))
    window.endSheet(window.attachedSheet!)
    settle("the message stayed") { window.attachedSheet == nil && input("attach").panel == nil }
    check(copies() == 2 && text("log") == log)

    // A panel keeps the `multiple` it opened with. The next one takes the new one.
    let several = open("attach")
    press("single")
    let row = { (host.snapshot?.row(find("attach")!, .formcontrol) as ExactSceneFormControl?)! }
    settle("still several") { row().flags & 32 == 0 }
    check(several.allowsMultipleSelection)
    answer(several, [sources[1], sources[0]])
    logs("[b.png,été 50%.txt image/png 4 text/plain 3]")
    check(input("attach").panel == nil && copies() == 3)
    let one = open("attach")
    check(!one.allowsMultipleSelection)
    press("several")
    settle("still single") { row().flags & 32 != 0 }
    check(!one.allowsMultipleSelection)
    answer(one, [])
    logs("[cancel]")

    // An input that leaves takes its panel with it, and this is no cancel.
    _ = open("attach")
    press("toggle")
    settle("the panel outlived its input") { window.attachedSheet == nil }
    press("toggle")
    settle("the input stayed away") { find("attach") != nil }
    check(text("log") == log)

    // An input that leaves during a copy gets nothing.
    let last = open("attach")
    answer(last, [sources[2]])
    settle("no copy") { FileManager.copyStarted.wait(timeout: .now()) == .success }
    press("toggle")
    settle("the input stayed") { find("attach") == nil }
    FileManager.copyMayEnd.signal()
    settle("kept the copy of an input that left") { copies() == 3 }
    check(text("log") == log)

    // The copies last as long as the window, and an unfinished one goes with it.
    press("toggle")
    settle("the input stayed away") { find("attach") != nil }
    answer(open("attach"), [sources[2]])
    settle("no copy") { FileManager.copyStarted.wait(timeout: .now()) == .success }
    check(copies() == 4)
    host.teardownForTermination()
    settle("kept copies after the window") { copies() == 0 }
    FileManager.copyMayEnd.signal()
  }
}
