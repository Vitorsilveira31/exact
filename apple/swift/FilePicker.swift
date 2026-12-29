import UIKit
import UniformTypeIdentifiers

final class DocumentRequest {
  private(set) weak var picker: UIDocumentPickerViewController?
  let input: NativeTarget
  private var importing = false
  var active: Bool { picker != nil || importing }

  init(_ picker: UIDocumentPickerViewController, _ input: NativeTarget) {
    self.picker = picker
    self.input = input
  }

  func beginImport(_ controller: UIDocumentPickerViewController) -> Bool {
    guard picker === controller else { return false }
    picker = nil
    importing = true
    return true
  }
}

final class SceneFilePicker: ScenePickerButton, UIDocumentPickerDelegate {
  fileprivate var request: DocumentRequest?
  private var types: [UTType] = []
  private var flags: UInt32 = 0

  func apply(_ host: SessionView, _ id: UInt32) {
    guard let snapshot = host.snapshot, let node = snapshot.node(id) else { return }
    if self.host == nil {
      addTarget(self, action: #selector(choose), for: .primaryActionTriggered)
      setTitleColor(.link, for: .normal)
    }
    if let target = request?.input.target,
      target.node != id || target.generation != node.generation || self.host !== host
    {
      retire()
    }
    self.host = host
    let label = snapshot.name(id)
    setTitle(label.isEmpty ? "Choose File" : label, for: .normal)
    accessibilityLabel = currentTitle
    isEnabled = node.flags & SceneFlag.disabled == 0
    flags = (snapshot.row(id, .formcontrol) as ExactSceneFormControl?)?.flags ?? 0
    types = PickedFiles.types(snapshot.text(id), owner: host)
  }

  override var tag: Int {
    didSet { if tag != oldValue { retire() } }
  }

  override var isEnabled: Bool {
    didSet { if !isEnabled { retire() } }
  }

  override func didMoveToWindow() {
    super.didMoveToWindow()
    guard window == nil, let pending = request else { return }
    // Moving a mounted input between containers can detach it for part of a turn.
    DispatchQueue.main.async { [self] in
      if window == nil, request === pending { retire() }
    }
  }

  override var isUserInteractionEnabled: Bool {
    didSet { if !isUserInteractionEnabled { retire() } }
  }

  override func didMoveToSuperview() {
    super.didMoveToSuperview()
    if superview == nil, let id = request?.input.target.node,
      host?.snapshot == nil || host?.views[id] !== self
    {
      retire()
    }
  }

  private func retire() {
    let picker = request?.picker
    request = nil
    picker?.dismiss(animated: false)
  }

  @objc private func choose() {
    guard request?.active != true, let (owner, target) = presentation() else { return }
    let picker = UIDocumentPickerViewController(forOpeningContentTypes: types, asCopy: true)
    picker.allowsMultipleSelection = flags & 32 != 0
    picker.delegate = self
    request = DocumentRequest(picker, target)
    present(picker, from: owner)
  }

  private func finish(_ completed: DocumentRequest) -> NativeTarget? {
    guard request === completed else { return nil }
    request = nil
    guard let snapshot = host?.snapshot else { return nil }
    // Keep the opening session and mount even if the scene advanced during the copy.
    var input = completed.input
    input.target.revision = snapshot.header.revision
    return input
  }

  func documentPickerWasCancelled(_ controller: UIDocumentPickerViewController) {
    guard let request, request.picker === controller, let input = finish(request) else { return }
    if linksFileCancel() && flags & 64 != 0 { deliver(input, "", events: [.filecancel]) }
  }

  func documentPicker(
    _ controller: UIDocumentPickerViewController, didPickDocumentsAt urls: [URL]
  ) {
    guard let request, request.beginImport(controller) else { return }
    // The input can turn single while the picker is open.
    guard !urls.isEmpty, controller.allowsMultipleSelection || urls.count == 1 else {
      self.request = nil
      return
    }
    Task { [weak self] in
      let result = await Task.detached(priority: .userInitiated) {
        try PickedFiles.copy(urls, under: FileManager.default.temporaryDirectory)
      }.result
      let input = self?.finish(request)
      switch result {
      case .failure:
        guard let input, let self else { return }
        if linksFileError() && self.flags & 256 != 0 {
          self.deliver(input, "", events: [.fileerror])
        } else if self.recipient(input) != nil {
          // A fresh error has no provider name, URL or underlying error.
          UIAccessibility.post(
            notification: .announcement, argument: CocoaError(.fileReadUnknown).localizedDescription
          )
        }
      case .success(let files):
        guard let input, let self, let host = self.host, self.deliver(input, files.payload) else {
          Task.detached { [dir = files.directory] in try? FileManager.default.removeItem(at: dir) }
          return
        }
        registerPickedFiles(host, files.directory, files.paths)
      }
    }
  }
}

@MainActor func openFilePicker(_ button: UIButton) -> UIViewController? {
  guard let file = button as? SceneFilePicker, file.request?.active != true else { return nil }
  file.sendActions(for: .primaryActionTriggered)
  return file.request?.picker
}
