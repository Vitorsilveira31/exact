import AppKit

typealias PasteBoard = NSPasteboard

func pastedHTML(_ board: NSPasteboard) -> Data? {
  // AppKit joins plain strings but returns HTML from only the first matching item.
  guard board.pasteboardItems?.count == 1 else { return nil }
  return board.data(forType: .html)
}

/// A single-line field that hears `paste` brings its own editor. The others share the window's.
final class MacPasteCell: SceneTextFieldCell {
  private lazy var editor: MacPasteEditor = {
    let editor = MacPasteEditor()
    editor.isFieldEditor = true
    return editor
  }()

  override func fieldEditor(for view: NSView) -> NSTextView? {
    MacPastes.hears(view as? SceneTextField) ? editor : nil
  }
}

typealias MacLineCell = MacPasteCell

private final class MacPasteEditor: NSTextView {
  private let pastes = MacPastes()
  private var field: SceneTextField? { (delegate as AnyObject?) as? SceneTextField }

  override func paste(_ sender: Any?) {
    if !pastes.deliver(self, to: field) { super.paste(sender) }
  }

  override func pasteAsPlainText(_ sender: Any?) {
    if !pastes.deliver(self, to: field, plain: true) { super.pasteAsPlainText(sender) }
  }

  override func validateUserInterfaceItem(_ item: any NSValidatedUserInterfaceItem) -> Bool {
    MacPastes.offers(item, self, to: field) || super.validateUserInterfaceItem(item)
  }
}

final class MacAreaView: MacPasteBase {
  private let pastes = MacPastes()

  override func paste(_ sender: Any?) {
    if !pastes.deliver(self, to: self) { super.paste(sender) }
  }

  override func pasteAsPlainText(_ sender: Any?) {
    if !pastes.deliver(self, to: self, plain: true) { super.pasteAsPlainText(sender) }
  }

  override func validateUserInterfaceItem(_ item: any NSValidatedUserInterfaceItem) -> Bool {
    MacPastes.offers(item, self, to: self) || super.validateUserInterfaceItem(item)
  }
}

@MainActor private final class MacPastes {
  enum Source: Sendable {
    case file(URL)
    case bitmap(Data)
  }

  private let order = PasteOrder()

  static func hears(_ field: (any MacTextDraft)?) -> Bool {
    guard let field,
      let row: ExactSceneFieldHints = field.host?.snapshot?.row(field.nodeId, .fieldhints)
    else { return false }
    return row.editor_events & 4 != 0
  }

  /// AppKit offers Paste only for the types its editor reads, and a plain editor reads no image.
  static func offers(
    _ item: any NSValidatedUserInterfaceItem, _ editor: NSTextView, to field: (any MacTextDraft)?
  ) -> Bool {
    (item.action == #selector(NSTextView.pasteAsPlainText(_:))
      || item.action == #selector(NSText.paste(_:))) && accepts(editor, field)
      && NSPasteboard.general.availableType(from: [.fileURL, .png, .tiff]) != nil
  }

  /// Returns whether the handler took files, which leaves AppKit nothing to insert.
  func deliver(_ editor: NSTextView, to field: (any MacTextDraft)?, plain: Bool = false) -> Bool {
    guard Self.accepts(editor, field), let field, let host = field.host,
      let node = host.snapshot?.node(field.nodeId)
    else { return false }
    let board = NSPasteboard.general
    let ((text, sources), html) = PasteHTML.read(board, plain: plain) {
      Self.contents(board, editor, plain: plain)
    }
    // The app reads these where an `app:/tmp/` path resolves on a Mac.
    let files = PastedFiles(
      under: FileManager.default.temporaryDirectory
        .appendingPathComponent(Bundle.main.bundleIdentifier ?? ""))
    let report = { @MainActor [weak host] (paths: [PastedFile]?) in
      guard let paths else {
        NSSound.beep()
        return false
      }
      guard let host, !host.retired else { return false }
      return hand(paths, of: files, to: host) {
        host.post(paste: text, html, files: paths, to: node)
      }
    }
    guard !sources.isEmpty else {
      if !text.isEmpty { order.send(report: report) }
      return false
    }
    order.send(files, { try Self.copy(sources, to: files) }, report: report)
    return true
  }

  private static func accepts(_ editor: NSTextView, _ field: (any MacTextDraft)?) -> Bool {
    editor.isEditable && !editor.hasMarkedText() && hears(field)
  }

  private static func contents(
    _ board: NSPasteboard, _ editor: NSTextView, plain: Bool
  ) -> (text: String, sources: [Source]) {
    let text =
      board.string(forType: .string) ?? (plain ? nil : macMarkdownText(editor, board)) ?? ""
    let urls = board.readObjects(
      forClasses: [NSURL.self], options: [.urlReadingFileURLsOnly: true])
    // A file that is gone still counts, so its copy fails and nothing arrives.
    let files = (urls as? [URL] ?? []).filter {
      (try? $0.resourceValues(forKeys: [.isRegularFileKey]))?.isRegularFile ?? true
    }
    if !files.isEmpty { return (text, files.map(Source.file)) }
    // Office apps add a picture of the text they copy.
    guard let type = board.availableType(from: [.png, .tiff]),
      text.isEmpty || pastesAddress(NSURL(from: board) as URL?, as: text),
      let data = board.data(forType: type)
    else { return (text, []) }
    return (text, [.bitmap(data)])
  }

  nonisolated private static func copy(
    _ sources: [Source], to files: PastedFiles
  ) throws -> [PastedFile] {
    try sources.enumerated().map { index, source in
      switch source {
      case .file(let url):
        return try files.add(index, url.lastPathComponent) {
          try FileManager.default.copyItem(at: url, to: $0)
        }
      case .bitmap(let data):
        guard let png = NSBitmapImageRep(data: data)?.representation(using: .png, properties: [:])
        else { throw CocoaError(.fileReadCorruptFile) }
        return try files.add(index, "image.png") { try png.write(to: $0) }
      }
    }
  }
}

extension SessionView {
  fileprivate func post(
    paste text: String, _ html: PasteHTML, files: [PastedFile], to field: ExactSceneNode
  ) -> Bool {
    guard let session, let snapshot, let node = snapshot.node(field.node),
      node.generation == field.generation, acceptsMacEditor(node, snapshot),
      postAppNativeEventWithRequest(
        session,
        ExactSceneTarget(
          revision: snapshot.header.revision, node: node.node, generation: node.generation),
        SceneNativeEvent.paste.rawValue, html.request,
        PastedFile.payload(files, html.payload(text)), snapshot, requireRun: true)
    else { return false }
    take()
    return true
  }
}
