import AppKit

/// Edits, saves and closes the window as a person would. `LESSON_CHECK` names the steps.
enum CheckLaunch: ExactLaunchPart {
  static func launch() throws -> () -> Void {
    let mode = environment["LESSON_CHECK"] ?? ""
    // The lesson opens once this file is gone.
    if mode == "away" || mode == "commands" { try Data().write(to: held) }
    Task { @MainActor in
      await Check().run(mode)
    }
    return {}
  }
}

private let environment = ProcessInfo.processInfo.environment
private let held = FileManager.default.homeDirectoryForCurrentUser
  .appendingPathComponent("waiting")

private func require(_ holds: Bool, _ what: String = "", line: Int = #line) {
  if holds { return }
  fputs("line \(line): \(what)\n", stderr)
  exit(1)
}

@MainActor private struct Check {
  private let files = FileManager.default
  private let home = FileManager.default.homeDirectoryForCurrentUser
  private var hold: URL { home.appendingPathComponent("hold") }

  private func until(_ what: String, _ ready: () -> Bool) async {
    let deadline = Date(timeIntervalSinceNow: 20)
    while !ready() {
      require(Date() < deadline, "waited for \(what)")
      try? await Task.sleep(nanoseconds: 5_000_000)
    }
  }

  /// The document opens while the reader is in another app.
  private func away() async {
    func window() -> ExactWindow? {
      NSApp.windows.lazy.compactMap { $0 as? ExactWindow }.first { $0.sessionView != nil }
    }
    await until("a window") { window() != nil }
    let window = window()!
    let file = NSApp.mainMenu!.items.first { $0.submenu?.title == "File" }!.submenu!
    func commands() -> [Int] {
      [#selector(NSDocument.save(_:)), #selector(NSDocument.saveAs(_:))].map { action in
        file.items.filter { $0.action == action }.count
      } + [file.items.filter { $0.title == "Open" }.count]
    }
    if !window.isKeyWindow { window.becomeKey() }
    await until("the app's own File command") { commands() == [0, 0, 1] }
    let center = NotificationCenter.default
    center.post(name: NSApplication.willResignActiveNotification, object: NSApp)
    window.resignKey()
    require(commands() == [0, 0, 1], "\(commands())")
    require(!file.items.contains { ["New", "Duplicate", "Revert to Saved…"].contains($0.title) })
    try! files.removeItem(at: held)
    await until("a document") { window.windowController?.document != nil }
    window.becomeKey()
    center.post(name: NSApplication.didBecomeActiveNotification, object: NSApp)
    require(commands() == [1, 1, 1], "\(commands())")
  }

  func run(_ mode: String) async {
    if mode == "away" || mode == "commands" {
      await away()
      if mode == "away" { exit(0) }
    }
    func window() -> ExactWindow? {
      NSApp.windows.lazy.compactMap { $0 as? ExactWindow }.first {
        $0.windowController?.document != nil
      }
    }
    if environment["LESSON_REFUSED"] != nil {
      func open() -> (SessionView, UInt32)? {
        let hosts = NSApp.windows.lazy.compactMap { ($0 as? ExactWindow)?.sessionView }
        guard let host = hosts.first(where: { $0.testIds.values.contains("refused") }) else {
          return nil
        }
        return (host, host.testIds.first { $0.value == "open" }!.key)
      }
      await until("a refused draft") { open() != nil }
      let (host, button) = open()!
      require(host.performAccessiblePress(button))
    }
    await until("a document") { window() != nil }
    let window = window()!
    let document = window.windowController!.document as! NSDocument
    func find(_ view: NSView) -> NSTextView? {
      view as? NSTextView ?? view.subviews.lazy.compactMap(find).first
    }
    await until("an editor") { find(window.contentView!) != nil }
    let editor = find(window.contentView!)!
    func saved(_ url: URL) -> String {
      (try? String(contentsOf: url.appendingPathComponent("text.txt"), encoding: .utf8)) ?? ""
    }
    let opened = (document.fileURL ?? document.autosavedContentsFileURL).map(saved) ?? ""
    await until("the saved text") { editor.string == opened }
    _ = window.makeFirstResponder(editor)
    func type(_ text: String) {
      editor.insertText(text, replacementRange: NSRange(location: NSNotFound, length: 0))
    }
    func save() {
      let file = NSApp.mainMenu!.items.first { $0.submenu?.title == "File" }!
      let item = file.submenu!.items.first { $0.action == #selector(NSDocument.save(_:)) }!
      require(item.keyEquivalent == "s")
      require(NSApp.sendAction(item.action!, to: document, from: item))
    }
    func write(
      _ url: URL, _ operation: NSDocument.SaveOperationType = .saveAsOperation
    ) async {
      await withCheckedContinuation { done in
        document.save(to: url, ofType: document.fileType!, for: operation) { error in
          require(error == nil, String(describing: error))
          done.resume()
        }
      }
    }
    func autosave() async {
      await withCheckedContinuation { done in
        document.autosave(withImplicitCancellability: false) { error in
          require(error == nil, String(describing: error))
          done.resume()
        }
      }
    }
    func audio(_ url: URL) -> [String] {
      let path = url.appendingPathComponent("media/audio.m4a").path
      let facts = try! files.attributesOfItem(atPath: path)
      return [FileAttributeKey.systemFileNumber, .modificationDate].map { "\(facts[$0]!)" }
    }

    switch mode {
    case "commands":
      let host = window.sessionView!
      require(host.performAccessiblePress(host.testIds.first { $0.value == "lesson" }!.key))
      await until("the lesson route") {
        stringBytes { exact_session_url(host.session, $0) } == "/lesson"
      }
      let url = home.appendingPathComponent("One.lesson")
      type("A")
      await write(url)
      type("B")
      func open(_ name: String) async -> (NSDocument, NSTextView) {
        let existing = NSDocumentController.shared.documents
        let file = NSApp.mainMenu!.items.first { $0.submenu?.title == "File" }!.submenu!
        let item = file.item(withTitle: name)!
        require(NSApp.sendAction(item.action!, to: document, from: item))
        func next() -> NSDocument? {
          NSDocumentController.shared.documents.first { !existing.contains($0) }
        }
        await until(name) { next() != nil }
        let other = next()!
        let child = other.windowControllers.first!.window as! ExactWindow
        require(
          child.sessionView!.startURL == "/lesson",
          "opened \(child.sessionView!.startURL) instead of /lesson")
        let view = child.contentView!
        await until("an independent editor") { find(view) != nil }
        return (other, find(view)!)
      }
      let (copy, second) = await open("Duplicate")
      await until("the edits in the copy") { second.string == "AB" }
      require(document.isDocumentEdited && copy.isDocumentEdited && copy.fileURL == nil)
      require(saved(url) == "A" && audio(url)[0] != audio(copy.autosavedContentsFileURL!)[0])
      let file = NSApp.mainMenu!.items.first { $0.submenu?.title == "File" }!.submenu!
      // The lesson reader refuses a question mark. Only the first copy may be recovered.
      type("?")
      let duplicate = file.item(withTitle: "Duplicate")!
      require(NSApp.sendAction(duplicate.action!, to: document, from: duplicate))
      await until("the refused duplicate") {
        NSApp.windows.contains {
          ($0 as? ExactWindow)?.sessionView?.testIds.values.contains("refused") == true
        }
      }
      let drafts = copy.autosavedContentsFileURL!.deletingLastPathComponent()
      require(
        try! files.contentsOfDirectory(atPath: drafts.path).filter { $0.hasSuffix(".lesson") }.count
          == 1)
      let revert = file.item(withTitle: "Revert to Saved…")!
      require(document.validateMenuItem(revert))
      require(NSApp.sendAction(revert.action!, to: document, from: revert))
      await until("confirmation before reverting") { window.attachedSheet != nil }
      require(!document.validateMenuItem(revert))
      var answered = false
      document.autosave(withImplicitCancellability: false) { error in
        require(error == nil)
        answered = true
      }
      window.endSheet(window.attachedSheet!, returnCode: .alertFirstButtonReturn)
      await until("the saved text after Revert") { answered && editor.string == "A" }
      require(saved(url) == "A")
      require(!document.isDocumentEdited && second.string == "AB")
      let (new, third) = await open("New")
      require(third.string.isEmpty && !new.isDocumentEdited && new.fileURL == nil)
      require(
        new.autosavedContentsFileURL == nil && NSDocumentController.shared.documents.count == 3)
      require(host.performAccessiblePress(host.testIds.first { $0.value == "open" }!.key))
      await until("a different writer") { editor.string == "Book" }
      let book = window.windowController!.document as! NSDocument
      require(book.fileType == "test.lesson.book" && copy.fileType == "test.lesson.document")
      let target = home.appendingPathComponent("Two.book")
      await withCheckedContinuation { done in
        book.save(to: target, ofType: book.fileType!, for: .saveAsOperation) { error in
          require(error == nil, String(describing: error))
          done.resume()
        }
      }
      copy.close()
      exit(0)
    case "save":
      require(!document.isDocumentEdited && document.fileURL == nil)
      let url = home.appendingPathComponent("One.lesson")
      type("A")
      await until("an unsaved edit") { document.isDocumentEdited }
      await write(url)
      require(saved(url) == "A" && !document.isDocumentEdited)
      require(window.title == "One" && window.representedURL == url)
      let first = audio(url)

      // Two saves and an autosave are asked for while the first one writes.
      try! files.createDirectory(at: hold, withIntermediateDirectories: true)
      func writing(_ text: String) -> URL { hold.appendingPathComponent(text) }
      func started(_ text: String, over old: String) async {
        await until("a save of \(text)") { files.fileExists(atPath: writing(text).path) }
        require(saved(url) == old, "\(saved(url)) before \(text)")
        require((try! files.contentsOfDirectory(atPath: hold.path)) == [text])
      }
      type("B")
      save()
      await started("AB", over: "A")
      type("C")
      save()
      type("D")
      var autosaved = 0
      document.autosave(withImplicitCancellability: false) { error in
        require(error == nil, String(describing: error))
        autosaved += 1
      }
      type("E")
      save()
      try! files.removeItem(at: writing("AB"))
      // A waiting save covers every edit made before it starts.
      await started("ABCDE", over: "AB")
      require(document.isDocumentEdited && autosaved == 0)
      type("F")
      try! files.removeItem(at: writing("ABCDE"))
      await started("ABCDEF", over: "ABCDE")
      require(document.isDocumentEdited && autosaved == 0)
      type("G")
      try! files.removeItem(at: writing("ABCDEF"))
      await started("ABCDEFG", over: "ABCDEF")
      require(document.isDocumentEdited && autosaved == 1)
      type("H")
      try! files.removeItem(at: writing("ABCDEFG"))
      await until("the last save") { saved(url) == "ABCDEFG" }
      await until("the last edit") { document.isDocumentEdited }
      try! files.removeItem(at: hold)
      save()
      await until("no unsaved edit") { !document.isDocumentEdited }
      require(saved(url) == "ABCDEFGH" && audio(url) == first, "rewrote the audio")

      // AppKit asks for an autosave's write in a later turn, so the other save must wait for it.
      func saveTwice() async -> [Bool] {
        var saved: [Bool] = []
        document.autosave(withImplicitCancellability: false) { saved.append($0 == nil) }
        document.save(to: url, ofType: document.fileType!, for: .saveOperation) {
          saved.append($0 == nil)
        }
        await until("two answers") { saved.count == 2 }
        return saved
      }
      // The writer refuses this text. The saved package stays, and later saves work.
      type("!")
      await until("an unsaved edit") { document.isDocumentEdited }
      let refused = await saveTwice()
      require(refused == [false, false] && saved(url) == "ABCDEFGH" && document.isDocumentEdited)
      editor.deleteBackward(nil)
      type("I")
      let written = await saveTwice()
      require(written == [true, true] && saved(url) == "ABCDEFGHI" && audio(url) == first)

      // Another name gets files of its own.
      let copy = home.appendingPathComponent("Two.lesson")
      await write(copy)
      require(saved(copy) == "ABCDEFGHI" && audio(copy)[0] != first[0] && audio(url) == first)
      exit(0)
    case "close":
      type("X")
      window.performClose(nil)
    case "quit":
      // In one turn, as a keystroke and Command-Q can be, and outside the main queue that Swift needs.
      RunLoop.main.perform {
        MainActor.assumeIsolated {
          type("Y")
          NSApp.terminate(nil)
        }
      }
    case "untitled":
      type("Z")
      window.performClose(nil)
      await until("a question") { window.attachedSheet != nil }
      require(window.isVisible && document.isDocumentEdited)
      exit(0)
    case "draft":
      // The app stops after an autosave.
      type(environment["LESSON_TEXT"]!)
      await until("an unsaved edit") { document.isDocumentEdited }
      await autosave()
      require(document.fileURL == nil && document.autosavedContentsFileURL != nil)
      _exit(0)
    case "recover":
      let draft = document.autosavedContentsFileURL!
      require(document.fileURL == nil && document.isDocumentEdited)
      let voice = audio(draft)
      type("X")
      await until("an unsaved edit") { document.hasUnautosavedChanges }
      await autosave()
      require(document.autosavedContentsFileURL == draft && saved(draft).contains("X"))
      require(audio(draft) == voice, "rewrote the audio")
      if environment["LESSON_THEN"] == "discard" {
        document.close()
      } else {
        await write(home.appendingPathComponent("One.lesson"))
      }
      require(!files.fileExists(atPath: draft.path))
      exit(0)
    case "new":
      require(!document.isDocumentEdited && document.autosavedContentsFileURL == nil)
      require(NSDocumentController.shared.documents == [document])
      NSApp.terminate(nil)
    case "keep":
      type("X")
      await until("an unsaved edit") { document.isDocumentEdited }
      save()
      await until("a save") { !document.isDocumentEdited }
      exit(0)
    case "replace":
      let host = window.sessionView!
      require(host.performAccessiblePress(host.testIds.first { $0.value == "open" }!.key))
      await until("the second lesson") { editor.string == "Next" }
      let next = window.windowController!.document as! NSDocument
      require(
        window.isVisible && next !== document && window.title == next.displayName,
        "\(window.isVisible) \(next !== document) \(window.title)")
      require(NSDocumentController.shared.documents == [next] && next.windowControllers.count == 1)
      type("X")
      window.performClose(nil)
    default:
      break
    }
  }
}
