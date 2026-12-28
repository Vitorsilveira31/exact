import AppKit

enum CheckLaunch: ExactLaunchPart {
  static func launch() throws -> () -> Void {
    Task { @MainActor in await check() }
    return {}
  }
}

/// The folder that the panel answers with. The first one is on a memory stick.
@MainActor private var folder = URL(
  fileURLWithPath: ProcessInfo.processInfo.environment["EXPORTS"]!, isDirectory: true)

/// The app may be behind others and the folder is chosen by the test.
extension NSApplication {
  @objc fileprivate var fixtureActive: Bool { true }
}
extension NSOpenPanel {
  @MainActor @objc fileprivate var fixtureURL: URL? { folder }
}

@MainActor private func replace(_ type: AnyClass, _ old: Selector, _ new: Selector) {
  method_setImplementation(
    class_getInstanceMethod(type, old)!,
    method_getImplementation(class_getInstanceMethod(type, new)!))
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
      require(Date() < deadline, "waited for \(what)", line: line)
      try? await Task.sleep(nanoseconds: 5_000_000)
    }
  }
  replace(
    NSApplication.self, #selector(getter: NSApplication.isActive),
    #selector(getter: NSApplication.fixtureActive))
  replace(
    NSOpenPanel.self, #selector(getter: NSOpenPanel.url),
    #selector(getter: NSOpenPanel.fixtureURL))
  let files = FileManager.default

  func window() -> ExactWindow? { NSApp.windows.lazy.compactMap { $0 as? ExactWindow }.first }
  func find(_ id: String) -> UInt32? {
    window()?.sessionView?.testIds.first { $0.value == id }?.key
  }
  await until("the decks") { find("export") != nil }
  let window = window()!
  let host = window.sessionView!
  func note(_ id: String) -> String { host.snapshot?.text(find("\(id) note")!) ?? "" }
  func box(_ id: String) -> NSButton { (host.views[find(id)!] as! SceneCheckboxView).button }
  func ticked(_ id: String) -> Bool { box(id).state == .on }
  func tick(_ id: String, _ on: Bool) async {
    box(id).performClick(nil)
    await until("\(id) \(on)") { ticked(id) == on }
  }
  func open() async -> NSOpenPanel {
    require(host.performAccessiblePress(find("export")!), "Export was refused")
    await until("a folder panel") { window.attachedSheet is NSOpenPanel }
    return window.attachedSheet as! NSOpenPanel
  }
  func texts() -> [String: String] {
    Dictionary(
      uniqueKeysWithValues: try! files.contentsOfDirectory(atPath: folder.path).filter {
        !$0.hasPrefix(".")
      }.map {
        ($0, try! String(contentsOf: folder.appendingPathComponent($0), encoding: .utf8))
      })
  }

  let decks = ["Spanish", "Japanese", "Welsh"]
  for deck in decks { await tick(deck, true) }

  // One panel for the three decks. Cancelling writes nothing and keeps the selection.
  let first = await open()
  require(first.canChooseDirectories && !first.canChooseFiles && first.sheetParent === window)
  first.cancel(nil)
  await until("the cancelled panel to close") { window.attachedSheet == nil }
  try? await Task.sleep(nanoseconds: 200_000_000)
  require(texts().isEmpty && decks.allSatisfy(ticked), "\(texts())")

  // Another app takes one name while the panel is open.
  let second = await open()
  let japanese = folder.appendingPathComponent("Japanese.tsv")
  try! Data("keep".utf8).write(to: japanese)
  window.endSheet(second, returnCode: .OK)
  await until("the outcomes") { decks.map(note) == ["written", "exists", "written"] }
  let written = ["Spanish.tsv": "hola\thello\n", "Welsh.tsv": "bore da\tgood morning\n"]
  require(texts() == written.merging(["Japanese.tsv": "keep"]) { $1 }, "\(texts())")
  await until("the one deck that is left") { decks.map(ticked) == [false, true, false] }

  // The same press writes it once its name is free.
  try! files.moveItem(at: japanese, to: folder.appendingPathComponent("Old.tsv"))
  window.endSheet(await open(), returnCode: .OK)
  await until("the retry") { note("Japanese") == "written" }
  require(texts() == written.merging(["Japanese.tsv": "猫\tcat\n", "Old.tsv": "keep"]) { $1 })
  await until("an empty selection") { !decks.contains(where: ticked) }

  // A full disk takes no text, and no empty file stays behind.
  await tick("Welsh", true)
  try! files.removeItem(at: folder.appendingPathComponent("Welsh.tsv"))
  let filler = folder.appendingPathComponent(".filler", isDirectory: true)
  try! files.createDirectory(at: filler, withIntermediateDirectories: false)
  var (count, size) = (0, 1 << 20)
  while size >= 512 {
    let file = filler.appendingPathComponent("\(count)")
    if (try? Data(count: size).write(to: file)) != nil { count += 1 } else { size /= 2 }
  }
  window.endSheet(await open(), returnCode: .OK)
  await until("the failure on a full disk") { note("Welsh") == "failed" }
  require(texts().keys.sorted() == ["Japanese.tsv", "Old.tsv", "Spanish.tsv"], "\(texts())")
  require(ticked("Welsh"))
  try! files.removeItem(at: filler)
  window.endSheet(await open(), returnCode: .OK)
  await until("a file on the disk with room") { note("Welsh") == "written" }

  // A folder that takes no file.
  await tick("Welsh", true)
  folder = files.homeDirectoryForCurrentUser.appendingPathComponent("Locked", isDirectory: true)
  try! files.createDirectory(
    at: folder, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o500])
  window.endSheet(await open(), returnCode: .OK)
  await until("the failure") { note("Welsh") == "failed" }
  require(texts().isEmpty && ticked("Welsh"), "\(texts())")
  exit(0)
}
