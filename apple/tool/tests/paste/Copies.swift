import UniformTypeIdentifiers

extension PasteTests {
  /// Checks what one paste gives the handler, and what a paste that fails leaves behind.
  func checkCopies(_ area: PasteArea, _ host: SessionView) throws {
    let manager = FileManager.default
    let board = UIPasteboard.general
    let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    try manager.createDirectory(at: folder, withIntermediateDirectories: true)
    let picture = UIGraphicsImageRenderer(size: CGSize(width: 1, height: 1)).image { _ in }
    let png = try XCTUnwrap(picture.pngData())
    let chart = folder.appendingPathComponent("chart.png")
    try png.write(to: chart)
    let notes = folder.appendingPathComponent("notes.txt")
    try Data("words".utf8).write(to: notes)
    let picked = manager.temporaryDirectory.appendingPathComponent("picked")
    func copies() -> Int { (try? manager.contentsOfDirectory(atPath: picked.path).count) ?? 0 }
    func settle(_ what: String, _ seconds: Double = 20, _ ready: () -> Bool) {
      let deadline = Date().addingTimeInterval(seconds)
      while !ready() {
        guard Date() < deadline else { return XCTFail("\(what): \(host.pastes)") }
        RunLoop.current.run(until: Date().addingTimeInterval(0.05))
      }
    }
    func file(_ url: URL, _ name: String?, text: String? = nil) throws -> NSItemProvider {
      let item = try XCTUnwrap(NSItemProvider(contentsOf: url))
      if let text { item.registerObject(text as NSString, visibility: .all) }
      item.suggestedName = name
      return item
    }
    typealias Answer = @Sendable (Data?, (any Error)?) -> Void
    func data(_ load: @escaping @Sendable (@escaping Answer) -> Void) -> NSItemProvider {
      let item = NSItemProvider()
      item.registerDataRepresentation(
        forTypeIdentifier: UTType.png.identifier, visibility: .all
      ) {
        load($0)
        return nil
      }
      return item
    }

    for (label, items, names, text) in [
      ("a path as a name", [try file(chart, "../x.png")], ["x.png"], ""),
      ("a parent as a name", [try file(chart, "..")], ["file.png"], ""),
      ("a name without an extension", [try file(chart, "chart")], ["chart.png"], ""),
      (
        "a file and its name", [try file(chart, nil, text: "chart.png")], ["image.png"], "chart.png"
      ),
      (
        "a text file", [try file(chart, "a.png"), try file(notes, "b.txt")], ["a.png", "b.txt"], ""
      ),
      ("a text file's name", [try file(notes, "b.txt", text: "b.txt")], ["b.txt"], "b.txt"),
    ] {
      host.pastes = []
      board.itemProviders = items
      area.paste(nil)
      settle(label) { !host.pastes.isEmpty }
      let paste = (host.pastes.first ?? "").components(separatedBy: "\0")
      XCTAssertEqual(paste.count, names.count * 4 + 2, label)
      for (index, name) in names.enumerated() where index * 4 + 3 < paste.count {
        let start = index * 4
        XCTAssertTrue(paste[start].hasSuffix("/" + name), label)
        XCTAssertEqual(paste[start + 1], name, label)
        XCTAssertFalse(paste[start + 2].isEmpty, label)
        XCTAssertGreaterThan(Int(paste[start + 3]) ?? -1, 0, label)
      }
      XCTAssertEqual(paste.last, text, label)
    }

    let match = #selector(UIResponderStandardEditActions.pasteAndMatchStyle(_:))
    board.setData(png, forPasteboardType: "public.png")
    XCTAssertTrue(area.canPerformAction(match, withSender: nil))

    let before = copies()
    host.refuses = true
    area.paste(nil)
    settle("a refused paste") { host.refused == 1 }
    settle("a refused paste leaves its copy") { copies() == before && host.registered.isEmpty }
    host.refuses = false

    // The first item fails or never answers. Its paste ends, and the text pasted next arrives.
    // The system's clipboard would wait for that item too, so the editor gets these items directly.
    let items = class_getInstanceMethod(
      object_getClass(board), #selector(getter: UIPasteboard.itemProviders))!
    let failed = data { $0(nil, CocoaError(.fileReadUnknown)) }
    // An answer that is dropped counts as a failure.
    var kept: [Answer] = []
    let silent = data { answer in DispatchQueue.main.async { kept.append(answer) } }
    for (label, first, seconds) in [
      ("a failed copy", failed, 20.0), ("a silent app", silent, 90),
    ] {
      host.pastes = []
      board.setData(png, forPasteboardType: "public.png")
      let given = [first, data { [png] in $0(png, nil) }]
      let read: @convention(block) (UIPasteboard) -> [NSItemProvider] = { _ in given }
      let system = method_setImplementation(items, imp_implementationWithBlock(read))
      area.paste(nil)
      method_setImplementation(items, system)
      board.string = "next"
      area.paste(nil)
      XCTAssertEqual(host.pastes, [], "\(label): the text passed the files")
      settle(label, seconds) { !host.pastes.isEmpty }
      XCTAssertEqual(host.pastes, ["\0next"], label)
      XCTAssertEqual(copies(), before, "\(label) left a copy")
    }
  }
}
