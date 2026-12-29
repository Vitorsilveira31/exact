import AppKit
import UniformTypeIdentifiers

/// A push button that opens the file panel as a sheet on its own window and hands copies of
/// the chosen files to the app.
@MainActor
final class MacFilePicker: NSButton {
  private(set) var nodeId: UInt32 = 0
  private var generation: UInt32 = 0
  private weak var host: SessionView?
  private var types: [UTType] = []
  /// AppKit keeps the panel's folder and view under this name, also after a relaunch.
  private var purpose: NSUserInterfaceItemIdentifier?
  private var flags: UInt32 = 0
  /// The open panel, or the last one while its files are copied.
  private(set) var panel: NSOpenPanel?

  override var canBecomeKeyView: Bool { isMacTabStop || super.canBecomeKeyView }

  override func hitTest(_ point: NSPoint) -> NSView? {
    refusesFirstResponder ? nil : super.hitTest(point)
  }

  func resetForRecycle(newId: UInt32) {
    close()
    host = nil
    nodeId = newId
  }

  override func viewWillMove(toWindow newWindow: NSWindow?) {
    if newWindow !== window { close() }
    super.viewWillMove(toWindow: newWindow)
  }

  func configure(
    _ view: SessionView, _ id: UInt32, _ snapshot: Snapshot, _ disabled: Bool, _ label: String,
    _ testId: String?
  ) {
    guard let node = snapshot.node(id) else { return }
    if host !== view || id != nodeId || generation != node.generation { close() }
    if host == nil {
      target = self
      action = #selector(choose)
      bezelStyle = .rounded
      lineBreakMode = .byTruncatingTail
    }
    host = view
    nodeId = id
    generation = node.generation
    isEnabled = !disabled
    title = label.isEmpty ? "Choose File" : label
    setAccessibilityLabel(title)
    setAccessibilityIdentifier(testId ?? "")
    cell?.setAccessibilityLabel(title)
    cell?.setAccessibilityIdentifier(testId ?? "")
    let row: ExactSceneFormControl? = snapshot.row(id, .formcontrol)
    flags = row?.flags ?? 0
    let text = snapshot.text(id).split(
      separator: "\0", maxSplits: 1, omittingEmptySubsequences: false)
    types = PickedFiles.types(String(text[0]), owner: view)
    purpose = text.count > 1 ? NSUserInterfaceItemIdentifier(String(text[1])) : nil
  }

  private func close() {
    let open = panel
    panel = nil
    if open?.sheetParent != nil { open?.cancel(nil) }
  }

  @objc private func choose() { open(MacPickerFocus()) }

  func open(_ focus: MacPickerFocus) {
    guard panel == nil, let window, window.attachedSheet == nil, owner != nil else { return }
    let panel = NSOpenPanel()
    panel.identifier = purpose
    panel.allowedContentTypes = types
    panel.allowsMultipleSelection = flags & 32 != 0
    self.panel = panel
    panel.beginSheetModal(for: window) { [weak self] response in
      guard let self, self.panel === panel else { return }
      focus.restore(host)
      finish(panel, response == .OK ? panel.urls : [])
    }
  }

  private func finish(_ panel: NSOpenPanel, _ urls: [URL]) {
    guard self.panel === panel else { return }
    guard !urls.isEmpty else {
      self.panel = nil
      if flags & 64 != 0 { post([.filecancel], "") }
      return
    }
    guard let imports = host?.importedFiles else {
      self.panel = nil
      return
    }
    Task { [weak self] in
      do {
        let files = try await imports.copy(urls)
        // The panel limits the choice by the `multiple` it opened with, which can have changed
        // since. The input can leave during the copy.
        guard let input = self?.take(back: panel), let host = input.owner?.0
        else { return imports.discard(files) }
        imports.hand(files, to: host) {
          input.post([.controlinput, .controlchange], files.payload)
        }
      } catch {
        guard let input = self?.take(back: panel), input.owner != nil, let window = input.window
        else { return }
        if input.flags & 256 != 0 {
          input.post([.fileerror], "")
        } else {
          await NSAlert(error: error).beginSheetModal(for: window)
        }
      }
    }
  }

  /// Makes room for another panel. Returns nil if the input was closed or reused since.
  private func take(back panel: NSOpenPanel) -> MacFilePicker? {
    guard self.panel === panel else { return nil }
    self.panel = nil
    return self
  }

  private var owner: (SessionView, UnsafeMutableRawPointer, Snapshot)? {
    guard isEnabled, window != nil, let host, host.views[nodeId] === self,
      let session = host.session, let snapshot = host.snapshot, !snapshot.inert(nodeId),
      snapshot.acceptsTarget(nodeId, generation: generation)
    else { return nil }
    return (host, session, snapshot)
  }

  /// Returns whether the session took one of the events.
  @discardableResult private func post(_ events: [SceneNativeEvent], _ value: String) -> Bool {
    guard let (host, session, snapshot) = owner else { return false }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: nodeId, generation: generation)
    // Both events carry the same files, so queue the second before the first can redraw.
    let taken = events.filter {
      postAppNativeEventWithRequest(
        session, target, $0.rawValue, 0, value, snapshot)
    }
    host.take()
    return !taken.isEmpty
  }
}
