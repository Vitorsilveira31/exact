import UniformTypeIdentifiers

@MainActor
final class MacTextExport: NSObject, NSOpenSavePanelDelegate {
  private var interval: UInt32 = 0
  private weak var owner: NSWindow?
  private var busy = false

  @objc private func resign(_ note: Notification? = nil) {
    NotificationCenter.default.removeObserver(self)
    owner = nil
  }

  func activation(_ host: SessionView) -> UInt64 {
    guard !busy, !host.retired, host.session != nil, let window = macInputWindow(host),
      NSApp.isActive, window.isVisible, window.isKeyWindow, !window.isMiniaturized,
      window.attachedSheet == nil
    else { return 0 }
    if owner !== window {
      resign()
      owner = window
      interval = interval == .max ? 1 : interval + 1
      let center = NotificationCenter.default
      center.addObserver(
        self, selector: #selector(resign), name: NSWindow.didResignKeyNotification, object: window)
      center.addObserver(
        self, selector: #selector(resign), name: NSApplication.willResignActiveNotification,
        object: NSApp)
    }
    return UInt64(interval)
  }

  func panel(_ sender: Any, validate url: URL) throws {
    guard url.isFileURL, !FileManager.default.fileExists(atPath: url.path) else {
      let reason = "Choose a new filename to keep the existing file."
      throw CocoaError(.fileWriteFileExists, userInfo: [NSLocalizedDescriptionKey: reason])
    }
  }

  func present(
    _ host: SessionView, _ token: UInt32, _ name: String, id: String?, _ data: Data
  ) {
    guard let window = owner, interval == token, activation(host) == UInt64(token),
      let session = host.session
    else { return }
    resign()
    let ext = (name as NSString).pathExtension.lowercased()
    func current(_ host: SessionView) -> Bool {
      !host.retired && host.session == session && macInputWindow(host) === window
    }
    func failed() {
      let alert = NSAlert()
      alert.messageText = "Couldn’t export this file."
      alert.informativeText = "Choose a new filename and a folder you can write to, then try again."
      alert.beginSheetModal(for: window)
    }
    guard let type = UTType(filenameExtension: ext) else { return failed() }
    let panel = NSSavePanel()
    // AppKit keeps a folder for each identifier, also after a relaunch.
    panel.identifier = id.map { NSUserInterfaceItemIdentifier($0) }
    panel.allowedContentTypes = [type]
    panel.nameFieldStringValue = name
    panel.showsTagField = false
    panel.isExtensionHidden = false
    panel.delegate = self
    panel.message = "Choose a new file for this copy."
    busy = true
    panel.beginSheetModal(for: window) { [weak host, self] response in
      panel.orderOut(nil)
      busy = false
      guard response != .cancel, let host, current(host) else { return }
      guard response == .OK, let url = panel.url, url.isFileURL,
        url.pathExtension.lowercased() == ext
      else { return failed() }
      busy = true
      Task {
        let ok = await Task.detached { Self.write(data, to: url) }.value
        busy = false
        if !ok && current(host) { failed() }
      }
    }
  }

  // Stage on the selected volume. A file created after validation must survive publication.
  nonisolated static func write(_ bytes: Data, to url: URL) -> Bool {
    let files = FileManager.default
    do {
      let dir = try files.url(
        for: .itemReplacementDirectory, in: .userDomainMask,
        appropriateFor: url, create: true)
      defer { try? files.removeItem(at: dir) }
      let staged = dir.appendingPathComponent("copy")
      try bytes.write(to: staged, options: .withoutOverwriting)
      if renamex_np(staged.path, url.path, UInt32(RENAME_EXCL)) == 0 { return true }
      // exFAT and FAT volumes refuse an exclusive rename. An empty new file claims the name there.
      guard errno == ENOTSUP else { return false }
      try Data().write(to: url, options: .withoutOverwriting)
      if rename(staged.path, url.path) == 0 { return true }
      try files.removeItem(at: url)
      return false
    } catch {
      return false
    }
  }
}

// One decoder per acknowledged batch. A partial command cannot cross a turn.
struct MacExportCommand {
  private var token: UInt32 = 0
  private var name = ""
  private var bytes = Data()

  @MainActor mutating func consume(_ host: SessionView, _ kind: UInt32, _ arg: UInt32) -> Bool {
    switch kind {
    case 76:
      self = MacExportCommand(token: arg)
    case 77 where token != 0 && bytes.isEmpty:
      if let scalar = Unicode.Scalar(arg) {
        name.unicodeScalars.append(scalar)
      } else {
        token = 0
      }
    case 78 where token != 0 && bytes.count < 65536:
      withUnsafeBytes(of: arg.littleEndian) { bytes.append(contentsOf: $0) }
    case 79 where token != 0 && !name.isEmpty:
      let count = Int(arg)
      if count <= bytes.count && bytes.count - count < 4 {
        // The command's `id` follows the filename after a NUL.
        let words = name.split(separator: "\0", maxSplits: 1).map(String.init)
        host.editorData.textExport.present(
          host, token, words[0], id: words.dropFirst().first, bytes.prefix(count))
      }
      token = 0
    default:
      token = 0
      return false
    }
    return true
  }
}
