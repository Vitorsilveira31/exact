let fixtureAppActive = true
let fixtureBoardName = "org.example.copied.\(ProcessInfo.processInfo.processIdentifier)"

/// Keeps the test away from the person's clipboard.
extension NSPasteboard {
  @objc class func fixtureBoard() -> NSPasteboard {
    NSPasteboard(name: .init(fixtureBoardName))
  }

  @objc dynamic func prepareLocalCopy(with options: ContentsOptions) -> Int {
    guard options.contains(.currentHostOnly) else { fatalError("missing currentHostOnly") }
    return prepareLocalCopy(with: options)
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let host = sessionView else { fatalError("Missing window") }
    method_exchangeImplementations(
      class_getClassMethod(NSPasteboard.self, #selector(getter: NSPasteboard.general))!,
      class_getClassMethod(NSPasteboard.self, #selector(NSPasteboard.fixtureBoard))!)
    let board = NSPasteboard(name: .init(fixtureBoardName))
    board.clearContents()
    defer { board.releaseGlobally() }
    // An optimized `precondition` prints no reason.
    func require(_ held: Bool, _ why: String) {
      if !held { fatalError(why) }
    }
    func node(_ id: String) -> UInt32? { host.testIds.first { $0.value == id }?.key }
    func label(_ id: String) -> String? { node(id).flatMap { host.snapshot?.text($0) } }
    func until(_ what: String, _ held: () -> Bool) {
      let deadline = Date().addingTimeInterval(15)
      while !held() {
        require(Date() < deadline, "\(what); offered \(label("offered") ?? "nil")")
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    /// What another process finds on the clipboard.
    func pasted() -> [String: String] {
      let paste = Process()
      paste.executableURL = URL(fileURLWithPath: "/usr/bin/osascript")
      paste.arguments = [
        "-l", "JavaScript", "-e",
        """
        ObjC.import('AppKit')
        const item = $.NSPasteboard.pasteboardWithName('\(fixtureBoardName)').pasteboardItems.js[0]
        const forms = {}
        for (const type of item.types.js) forms[type.js] = item.stringForType(type).js
        JSON.stringify(forms)
        """,
      ]
      let output = Pipe()
      paste.standardOutput = output
      try! paste.run()
      let data = output.fileHandleForReading.readDataToEndOfFile()
      paste.waitUntilExit()
      require(paste.terminationStatus == 0, "the other process did not paste")
      return try! JSONDecoder().decode([String: String].self, from: data)
    }
    /// Copies with a button, and compares the forms with what the other process finds.
    func copy(_ id: String, _ expected: [String: String]) {
      let before = board.changeCount
      require(host.performAccessiblePress(node(id)!), id)
      until("\(id) did not copy") {
        board.changeCount != before
          && Set(board.pasteboardItems![0].types.map(\.rawValue))
            == Set(expected.keys)
      }
      let found = pasted()
      require(found == expected, "\(id): \(found) is not \(expected)")
    }
    until("no first look") { label("offered") == "nothing" }

    // AppKit has no getter for the options of a copy. Observe them at the call.
    let prepare = class_getInstanceMethod(
      NSPasteboard.self, #selector(NSPasteboard.prepareForNewContents(with:)))!
    let local = class_getInstanceMethod(
      NSPasteboard.self, #selector(NSPasteboard.prepareLocalCopy(with:)))!
    method_exchangeImplementations(prepare, local)
    copy("note", ["public.utf8-plain-text": "Tea at four"])
    let meta = #"<meta charset="utf-8">"#
    copy(
      "styled",
      [
        "public.html": meta + "<b>Tea</b> at six", "public.utf8-plain-text": "*Tea* at six",
      ])
    method_exchangeImplementations(prepare, local)
    until("no answer") { label("copied") == "<b>Tea</b> at six" }
    copy(
      "derived",
      ["public.html": meta + "<b>Tea</b> at five", "public.utf8-plain-text": "Tea at five"])
    copy(
      "address",
      [
        "public.url": "https://example.org/k%C3%A4se?a=1&b=2",
        "public.url-name": "Käse & Tee",
        "public.utf8-plain-text": "https://example.org/käse?a=1&b=2",
      ])
    copy(
      "bare",
      [
        "public.url": "https://example.org/a",
        "public.utf8-plain-text": "https://example.org/a",
      ])

    /// Copies as another app, and opens a menu here.
    func holds(_ items: [[NSPasteboard.PasteboardType: String]], _ expected: String) {
      board.clearContents()
      board.writeObjects(
        items.map { values in
          let item = NSPasteboardItem()
          for (type, value) in values { item.setString(value, forType: type) }
          return item
        })
      NotificationCenter.default.post(name: NSMenu.didBeginTrackingNotification, object: NSMenu())
      until("\(items) is not \(expected)") { label("offered") == expected }
    }
    holds([[.string: "words"]], "text")
    holds([[.string: "words", .html: "<b>words</b>"]], "text html")
    holds([[.URL: "https://example.org"]], "text url")
    holds([[.png: ""]], "image")
    holds([[.fileURL: "file:///tmp/film.mov", .string: "film.mov"]], "url")
    holds([[.png: ""], [.string: "words"]], "text image")
    holds([], "nothing")
  }
}
