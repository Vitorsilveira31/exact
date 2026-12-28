import UIKit
import UniformTypeIdentifiers

typealias PasteBoard = UIPasteboard

func pastedHTML(_ board: UIPasteboard) -> Data? {
  board.data(forPasteboardType: UTType.html.identifier)
}

final class PasteField: PasteFieldBase {
  private let pastes = FieldPastes()

  override func canPerformAction(_ action: Selector, withSender sender: Any?) -> Bool {
    FieldPastes.offers(action, self) || super.canPerformAction(action, withSender: sender)
  }

  override func paste(_ sender: Any?) {
    if !pastes.deliver(self) { super.paste(sender) }
  }

  override func pasteAndMatchStyle(_ sender: Any?) {
    if !pastes.deliver(self, plain: true) { super.pasteAndMatchStyle(sender) }
  }
}

@MainActor final class FieldPastes {
  private let order = PasteOrder()

  /// UIKit offers a paste only for the types its editor reads, and a plain editor reads no image.
  static func offers(_ action: Selector, _ input: TextInputView) -> Bool {
    (action == #selector(UIResponderStandardEditActions.paste(_:))
      || action == #selector(UIResponderStandardEditActions.pasteAndMatchStyle(_:)))
      && target(input) != nil
      && UIPasteboard.general.types(forItemSet: nil)?.joined().contains(where: isFile) == true
  }

  /// Returns whether the handler took files, which leaves UIKit nothing to insert.
  func deliver(_ input: TextInputView, plain: Bool = false) -> Bool {
    guard let (host, node) = Self.target(input) else { return false }
    let ((text, items), html) = PasteHTML.read(.general, plain: plain, Self.contents)
    let files = PastedFiles(under: FileManager.default.temporaryDirectory)
    let report = { @MainActor [weak host] (paths: [PastedFile]?) in
      guard let paths else {
        UINotificationFeedbackGenerator().notificationOccurred(.error)
        return false
      }
      guard let host else { return false }
      return hand(paths, of: files, to: host) {
        host.post(paste: text, html, files: paths, to: node)
      }
    }
    guard !items.isEmpty else {
      if !text.isEmpty { order.send(report: report) }
      return false
    }
    // Every load starts inside the reader's own paste, so the system does not ask for permission.
    let copies = items.enumerated().map { PastedItem($1.0, $1.1, to: files, $0) }
    let deadline = DispatchTime.now() + .seconds(60)
    order.send(
      files, { try copies.map { $0.wait(until: deadline) }.map { try $0.get() } }, report: report)
    return true
  }

  private static func target(_ input: TextInputView) -> (SessionView, ExactSceneNode)? {
    let id = UInt32(clamping: input.tag)
    guard input.markedTextRange == nil, let host = input.textInputHost,
      let scene = host.snapshot, let node = scene.node(id),
      let hints: ExactSceneFieldHints = scene.row(id, .fieldhints), hints.editor_events & 4 != 0,
      host.textInputPermitsEdit(input)
    else { return nil }
    return (host, node)
  }

  private static func contents() -> (text: String, items: [(NSItemProvider, String)]) {
    let board = UIPasteboard.general
    let text = board.string ?? ""
    var items: [(NSItemProvider, String)] = []
    var files: [(NSItemProvider, String)] = []
    var hasText = false
    for item in board.itemProviders {
      let types = item.registeredTypeIdentifiers
      let hasAddress = types.contains(UTType.fileURL.identifier)
      // Text is a file only beside a file's address.
      let type = types.first(where: isFile) ?? (hasAddress ? types.first(where: isData) : nil)
      hasText =
        hasText || types.contains { $0 != type && UTType($0)?.conforms(to: .plainText) == true }
      guard let type else { continue }
      items.append((item, type))
      if hasAddress || item.suggestedName == text { files.append((item, type)) }
    }
    // Without text beside a copied file, UIKit gives its address or its contents.
    if !files.isEmpty { return (hasText ? text : "", files) }
    // Office apps add a picture of the text they copy.
    return (text, text.isEmpty || pastesAddress(board.url, as: text) ? items : [])
  }

  private static func isFile(_ identifier: String) -> Bool {
    isData(identifier) && UTType(identifier)?.conforms(to: .text) == false
  }

  private static func isData(_ identifier: String) -> Bool {
    guard let type = UTType(identifier), type.preferredFilenameExtension != nil else {
      return false
    }
    return type.conforms(to: .data) && !type.conforms(to: .url)
  }
}

/// UIKit deletes its own file when the load handler returns, so the handler makes the copy.
private final class PastedItem: @unchecked Sendable {
  private let loaded = DispatchSemaphore(value: 0)
  /// Held during the copy, so that a copy never outlives the wait for it.
  private let lock = NSLock()
  private var path: Result<PastedFile, any Error>?
  private var load: Progress?

  init(_ item: NSItemProvider, _ type: String, to files: PastedFiles, _ index: Int) {
    let kind = UTType(type)
    let name = item.suggestedName ?? (kind?.conforms(to: .image) == true ? "image" : "file")
    load = item.loadFileRepresentation(forTypeIdentifier: type) { url, error in
      self.lock.withLock {
        guard self.path == nil else { return }
        self.path = Result {
          guard let url else { throw error ?? CocoaError(.fileReadUnknown) }
          let ending =
            url.pathExtension.isEmpty ? kind?.preferredFilenameExtension : url.pathExtension
          return try files.add(index, name, ending: ending ?? "") {
            try FileManager.default.copyItem(at: url, to: $0)
          }
        }
      }
      self.loaded.signal()
    }
  }

  /// The other app can fail to answer. Its paste then ends, and the next one goes on.
  func wait(until deadline: DispatchTime) -> Result<PastedFile, any Error> {
    let answered = loaded.wait(timeout: deadline) == .success
    if !answered { load?.cancel() }
    return lock.withLock {
      let path = path ?? .failure(CocoaError(.fileReadUnknown))
      self.path = path
      return path
    }
  }
}

extension SessionView {
  fileprivate func post(
    paste text: String, _ html: PasteHTML, files: [PastedFile], to field: ExactSceneNode
  ) -> Bool {
    guard let scene = snapshot, let node = scene.node(field.node),
      node.generation == field.generation, node.flags & SceneFlag.disabled == 0,
      !scene.fieldInert(node.node), let target = scene.nativeTarget(node.node)
    else { return false }
    return nativeInput(
      target, .paste, request: html.request,
      value: PastedFile.payload(files, html.payload(text)))
  }
}
