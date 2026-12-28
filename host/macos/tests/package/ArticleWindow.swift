let fixtureAppActive = true
let fixtureBoardName = "org.example.article.\(ProcessInfo.processInfo.processIdentifier)"

/// Keeps the test away from the person's clipboard.
extension NSPasteboard {
  @objc class func fixtureBoard() -> NSPasteboard {
    NSPasteboard(name: .init(fixtureBoardName))
  }
}

extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    guard let host = sessionView else { fatalError("Missing window") }
    method_exchangeImplementations(
      class_getClassMethod(NSPasteboard.self, #selector(getter: NSPasteboard.general))!,
      class_getClassMethod(NSPasteboard.self, #selector(NSPasteboard.fixtureBoard))!)
    let board = NSPasteboard(name: .init(fixtureBoardName))
    defer { board.releaseGlobally() }
    func node(_ id: String) -> UInt32? { host.testIds.first { $0.value == id }?.key }
    func label(_ id: String) -> String? { node(id).flatMap { host.snapshot?.text($0) } }
    func until(_ id: String, _ expected: String) {
      let deadline = Date().addingTimeInterval(15)
      while label(id) != expected {
        precondition(Date() < deadline, "\(id): \(label(id) ?? "nil") is not \(expected)")
        _ = RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
    }
    func press(_ id: String) { precondition(host.performAccessiblePress(node(id)!), id) }
    until("status", "Nothing pasted")

    var looks = 0
    func menu(_ items: [[NSPasteboard.PasteboardType: String]], offers: Bool) {
      if node("looks") != nil { press("import") }
      board.clearContents()
      board.writeObjects(
        items.map { values in
          let item = NSPasteboardItem()
          for (type, value) in values { item.setString(value, forType: type) }
          return item
        })
      looks += 1
      press("import")
      until("looks", "Look \(looks)")
      precondition((node("paste") != nil) == offers, "\(items) offers \(!offers)")
    }
    let link = "https://example.org/article"
    menu([], offers: false)
    menu([[.string: link]], offers: true)
    menu([[.string: "example.org/article"]], offers: true)
    menu([[.string: "Read this again tomorrow"]], offers: false)
    menu([[.string: "The title of the page", .URL: link]], offers: false)
    menu([[.fileURL: "file:///tmp/example.org", .string: "example.org"]], offers: false)
    menu([[.png: ""], [.string: link]], offers: true)
    // Some apps copy a link without text.
    menu([[.URL: link]], offers: true)

    // Another app copies between the offer and the press.
    board.clearContents()
    board.setString("npm run build", forType: .string)
    press("paste")
    until("status", "Not an address")
  }
}
