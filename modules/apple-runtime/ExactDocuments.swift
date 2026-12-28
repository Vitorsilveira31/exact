import AppKit
import ExactModules

/// Saves the document of one window. AppKit chooses when to save and tracks unsaved edits.
@MainActor
public protocol ExactDocumentWriter: AnyObject, Sendable {
  associatedtype Snapshot: Sendable

  /// Copy what the next save needs. Edits made after this call belong to a later save.
  func snapshot() throws -> Snapshot

  /// Write a whole package. This runs away from the main actor and must not wait for it.
  nonisolated func write(_ snapshot: Snapshot, to package: ExactDocumentPackage) async throws
}

/// Reads a package back. A writer that is also a reader keeps a draft of a document that was never
/// saved, and gets it back at the next launch if the app stopped.
@MainActor
public protocol ExactDocumentReader: AnyObject {
  /// Take over the contents of a saved package or a draft.
  func read(from package: URL) throws
}

/// The package that one save produces. It replaces the saved one after the write returns.
public struct ExactDocumentPackage: Sendable {
  /// An empty folder to fill.
  public let url: URL
  /// The package as last saved, or a draft. Read it only during the write.
  public let saved: URL?
  fileprivate let linked: Bool

  /// Bring an unchanged file over from the saved package. `path` is relative to the package.
  /// Returns false when the saved package does not have it, and throws for a folder or a path that
  /// leads out of the package.
  public func keep(_ path: String) throws -> Bool {
    let parts = path.split(separator: "/", omittingEmptySubsequences: false)
    guard parts.allSatisfy({ !["", ".", ".."].contains($0) }) else { throw refused(path) }
    guard let saved = saved?.resolvingSymlinksInPath() else { return false }
    let files = FileManager.default
    let old = saved.appendingPathComponent(path).resolvingSymlinksInPath()
    guard old.pathComponents.starts(with: saved.pathComponents) else { throw refused(path) }
    var folder: ObjCBool = false
    guard files.fileExists(atPath: old.path, isDirectory: &folder) else { return false }
    if folder.boolValue { throw refused(path) }
    let new = url.appendingPathComponent(path)
    try files.createDirectory(
      at: new.deletingLastPathComponent(), withIntermediateDirectories: true)
    // A document saved under another name must not share its files with the first one.
    if linked, (try? files.linkItem(at: old, to: new)) != nil { return true }
    try? files.removeItem(at: new)
    try files.copyItem(at: old, to: new)
    return true
  }

  private func refused(_ path: String) -> Error {
    let reason = "keep needs the relative path of a file in the saved package, not \"\(path)\""
    return CocoaError(.fileWriteInvalidFileName, userInfo: [NSLocalizedDescriptionKey: reason])
  }
}

/// The window that edits a document. The host commits its focused field and pending turns.
@MainActor
public protocol ExactDocumentEditor: NSView {
  /// Returns true once Swift has every edit made in the window.
  func commitDocumentEdits() -> Bool
  /// Adopt the document's title and commands.
  func documentOpened()
  /// Prepare the window before the new session mounts its editor.
  func newDocumentWindow(prepare: (NSWindow) -> Void) -> NSWindow?
}

extension ExactModuleContext {
  /// The type requested by New or Duplicate, until the new window takes it.
  public var requestedDocumentType: String? {
    guard let window = displayView?.window else { return nil }
    return (NSDocumentController.shared as? ExactDocumentController)?.openings.object(
      forKey: window)?.type
  }

  /// Give this window a document, saved at `url` or not saved yet. A reader reads the package at
  /// `url`, or without one the draft that came back. Call `updateChangeCount(.changeDone)` on the
  /// result after each edit.
  public func openDocument(
    _ writer: some ExactDocumentWriter, ofType type: String? = nil, at url: URL? = nil
  ) throws
    -> NSDocument
  {
    guard let editor = displayView as? any ExactDocumentEditor, let window = editor.window else {
      throw ModuleCallError.declaredRefusal(reason: "A document needs an open window")
    }
    let controller = NSDocumentController.shared
    let host = controller as? ExactDocumentController
    let opening = host?.openings.object(forKey: window)
    let old = window.windowController?.document as? ExactPackageDocument
    guard old?.replaceable != false else { throw ModuleCallError.busy(resource: "document") }
    let reader = writer as? any ExactDocumentReader
    let saved = opening == nil ? url : nil
    let format = try ExactPackageDocument.Kind(type, saved: saved)
    guard opening == nil || opening?.type == format.type else {
      throw ModuleCallError.declaredRefusal(reason: "Use the writer for requestedDocumentType")
    }
    var draft: URL?
    if opening == nil, saved == nil, reader != nil, let host,
      let index = host.drafts.lastIndex(where: { format.matches($0) })
    {
      draft = host.drafts.remove(at: index)
    }
    if opening != nil, reader == nil { throw CocoaError(.featureUnsupported) }
    if let package = opening?.copyURL ?? saved ?? draft { try reader?.read(from: package) }
    let kind = reader == nil ? ExactPackageDocument.self : ExactDraftDocument.self
    let document = try kind.init(editor, kind: format, reader: reader, saved: saved, draft: draft) {
      [weak writer] in
      guard let writer else { throw CocoaError(.userCancelled) }
      let snapshot = try writer.snapshot()
      return { try await writer.write(snapshot, to: $0) }
    }
    if let opening, let host {
      guard host.openings.object(forKey: window) === opening else {
        throw CocoaError(.userCancelled)
      }
      if let copy = opening.copyURL {
        // Discover earlier drafts before this window adds its own.
        _ = host.drafts
        try FileManager.default.createDirectory(at: host.folder, withIntermediateDirectories: true)
        let adopted = host.folder.appendingPathComponent(copy.lastPathComponent)
        try FileManager.default.moveItem(at: copy, to: adopted)
        opening.copyURL = nil
        document.autosavedContentsFileURL = adopted
      }
      host.clearOpening(window)
    }
    document.addWindowController(window.windowController ?? NSWindowController(window: window))
    old?.close()
    controller.addDocument(document)
    if document.autosavedContentsFileURL != nil {
      document.updateChangeCount(.changeReadOtherContents)
    }
    editor.documentOpened()
    return document
  }
}

private class ExactPackageDocument: NSDocument {
  typealias Write = @Sendable (ExactDocumentPackage) async throws -> Void

  fileprivate struct Kind {
    let type: String, suffix: String

    func matches(_ url: URL) -> Bool {
      url.pathExtension.caseInsensitiveCompare(suffix) == .orderedSame
    }

    init(_ identifier: String?, saved: URL?) throws {
      let types =
        Bundle.main.object(forInfoDictionaryKey: "UTExportedTypeDeclarations") as? [[String: Any]]
        ?? []
      for row in types {
        guard let type = row["UTTypeIdentifier"] as? String,
          let tags = row["UTTypeTagSpecification"] as? [String: [String]],
          let suffix = tags["public.filename-extension"]?.first,
          identifier == type || (identifier == nil && types.count == 1)
        else { continue }
        (self.type, self.suffix) = (type, suffix)
        if let saved, !matches(saved) {
          throw ModuleCallError.declaredRefusal(
            reason: "Open a .\(suffix) package with the writer for \(type)")
        }
        return
      }
      throw ModuleCallError.declaredRefusal(
        reason: "Pass a type declared in host.macos.document to openDocument(_:ofType:at:)")
    }
  }

  private enum Step {
    case write, autosaveWrite, panel, autosave, save, close, revert

    /// Whether AppKit can ask for `next` to carry out this step. An autosave asks for its write
    /// in a later turn and holds the file until then, so no other write may come between.
    func asks(for next: Step) -> Bool {
      switch self {
      case .write, .autosaveWrite, .revert: false
      case .autosave: next == .autosaveWrite
      case .panel: next == .write
      case .save: next == .write || next == .panel
      case .close: next != .close && next != .revert
      }
    }
  }

  /// One step, from the request until AppKit has answered it.
  @MainActor private final class Request: NSObject {
    let step: Step
    let start: (Request, Bool) -> Void
    lazy var deadline = Date(timeIntervalSinceNow: 2)
    var answer: (Bool) -> Void = { _ in }

    init(_ step: Step, start: @escaping (Request, Bool) -> Void) {
      (self.step, self.start) = (step, start)
    }

    @objc func document(_: NSDocument, answered yes: Bool, info _: UnsafeMutableRawPointer?) {
      answer(yes)
    }
  }

  private let kind: Kind
  private let take: () throws -> Write
  fileprivate weak var reader: (any ExactDocumentReader)?
  fileprivate weak var editor: (any ExactDocumentEditor)?
  // AppKit passes nothing from the change token to `write`, and calls `write` again if it fails.
  // One write step runs at a time. It fills this on the main thread and empties it at its end.
  private nonisolated(unsafe) var snapshot: Result<Write, Error>?
  private var running: [Request] = []
  private var waiting: [Request] = []
  private var committing = false
  private var timer: Timer?

  required init(
    _ editor: any ExactDocumentEditor, kind: Kind, reader: (any ExactDocumentReader)?,
    saved url: URL?,
    draft: URL?,
    take: @escaping () throws -> Write
  ) throws {
    self.kind = kind
    self.editor = editor
    self.reader = reader
    self.take = take
    super.init()
    fileType = kind.type
    autosavedContentsFileURL = draft
    guard let url else { return }
    fileURL = url
    fileModificationDate =
      try url.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate
  }

  // Without a reader nothing could reopen a draft, so none is kept and closing asks.
  override class var autosavesInPlace: Bool { true }
  override class var autosavesDrafts: Bool { false }
  override func autosave(
    withImplicitCancellability cancellable: Bool, completionHandler: @escaping (Error?) -> Void
  ) {
    guard fileURL != nil || Self.autosavesDrafts else { return completionHandler(nil) }
    request(.autosave) { request, _ in
      let done = { (error: Error?) in
        self.finish(request)
        completionHandler(error)
      }
      // The save it waited for can have covered every edit.
      guard self.hasUnautosavedChanges else { return done(nil) }
      super.autosave(withImplicitCancellability: cancellable, completionHandler: done)
    }
  }
  override class func isNativeType(_ type: String) -> Bool { true }
  override func writableTypes(for _: NSDocument.SaveOperationType) -> [String] { [kind.type] }
  override func fileNameExtension(
    forType _: String, saveOperation _: NSDocument.SaveOperationType
  ) -> String? { kind.suffix }

  var replaceable: Bool { running.isEmpty && waiting.isEmpty && !isDocumentEdited }

  /// Calls back with true once Swift has the window's edits and no save is running, or with false
  /// if the edits take over two seconds.
  func afterEdits(_ done: @escaping (Bool) -> Void) {
    request(.close) { request, ready in
      self.finish(request)
      done(ready)
    }
  }

  fileprivate var canRevert: Bool {
    fileURL != nil && isDocumentEdited && !running.contains { $0.step == .revert }
      && !waiting.contains { $0.step == .revert }
  }

  // Keep an autosave from replacing the version on disk while the question is open.
  fileprivate func confirmRevert() {
    guard canRevert, let window = editor?.window, let fileURL, let fileType else { return }
    request(.revert) { request, ready in
      guard self.fileURL == fileURL, self.editor?.window === window, self.isDocumentEdited else {
        return self.finish(request)
      }
      let alert = NSAlert()
      if ready {
        alert.messageText = "Revert to the last saved version?"
        alert.informativeText = "Unsaved changes will be lost."
        alert.addButton(withTitle: "Revert")
        alert.addButton(withTitle: "Cancel")
      } else {
        alert.messageText = "The edit is still in progress"
        alert.informativeText = "Finish typing before reverting."
      }
      alert.beginSheetModal(for: window) { answer in
        defer { self.finish(request) }
        guard ready, answer == .alertFirstButtonReturn, self.fileURL == fileURL else { return }
        do { try self.revert(toContentsOf: fileURL, ofType: fileType) } catch {
          self.presentError(error)
        }
      }
    }
  }

  /// Start a step once only steps that can ask for it are running. AppKit would block the main
  /// thread to wait for another save.
  private func request(_ step: Step, start: @escaping (Request, Bool) -> Void) {
    waiting.append(Request(step, start: start))
    resume()
  }

  /// AppKit can still be ending its own activity when it answers, so the next step starts in the
  /// next pass of the run loop.
  private func finish(_ request: Request) {
    RunLoop.main.perform(inModes: [.common, .modalPanel]) {
      MainActor.assumeIsolated {
        self.running.removeAll { $0 === request }
        self.resume()
      }
    }
  }

  @objc private func resume() {
    guard !committing else { return }
    while let index = waiting.firstIndex(where: { next in
      running.allSatisfy { $0.step.asks(for: next.step) }
    }) {
      committing = true
      let ready = editor?.commitDocumentEdits() != false
      committing = false
      guard ready || Date() > waiting[index].deadline else { return poll() }
      let next = waiting.remove(at: index)
      running.append(next)
      next.start(next, ready)
    }
    timer?.invalidate()
    timer = nil
  }

  /// Nothing tells the document that Swift has the window's edits.
  private func poll() {
    guard timer == nil else { return }
    let timer = Timer(
      timeInterval: 0.01, target: self, selector: #selector(resume), userInfo: nil, repeats: true)
    for mode in [RunLoop.Mode.common, .modalPanel] { RunLoop.main.add(timer, forMode: mode) }
    self.timer = timer
  }

  /// Pass AppKit's answer to the caller and end the step.
  private func forward(
    _ request: Request, to delegate: Any?, _ selector: Selector?, _ info: UnsafeMutableRawPointer?
  ) -> Selector {
    request.answer = { [unowned request] yes in
      self.finish(request)
      reply(self, delegate, selector, yes, info)
    }
    return #selector(Request.document(_:answered:info:))
  }

  // An edit that arrives after its deadline marks the document again, so a save can go ahead.
  override func save(
    withDelegate delegate: Any?, didSave: Selector?, contextInfo: UnsafeMutableRawPointer?
  ) {
    request(.save) { request, _ in
      let answered = self.forward(request, to: delegate, didSave, contextInfo)
      super.save(withDelegate: request, didSave: answered, contextInfo: nil)
    }
  }

  override func runModalSavePanel(
    for operation: NSDocument.SaveOperationType, delegate: Any?, didSave: Selector?,
    contextInfo: UnsafeMutableRawPointer?
  ) {
    request(.panel) { request, _ in
      let answered = self.forward(request, to: delegate, didSave, contextInfo)
      super.runModalSavePanel(
        for: operation, delegate: request, didSave: answered, contextInfo: nil)
    }
  }

  override func canClose(
    withDelegate delegate: Any, shouldClose: Selector?, contextInfo: UnsafeMutableRawPointer?
  ) {
    request(.close) { request, ready in
      let answered = self.forward(request, to: delegate, shouldClose, contextInfo)
      if ready {
        super.canClose(withDelegate: request, shouldClose: answered, contextInfo: nil)
      } else {
        explainOpenWindow()
        request.answer(false)
      }
    }
  }

  override func save(
    to url: URL, ofType type: String, for operation: NSDocument.SaveOperationType,
    completionHandler: @escaping (Error?) -> Void
  ) {
    guard type == kind.type else { return completionHandler(CocoaError(.fileWriteInvalidFileName)) }
    let autosaves: [NSDocument.SaveOperationType] = [
      .autosaveInPlaceOperation, .autosaveElsewhereOperation,
    ]
    request(autosaves.contains(operation) ? .autosaveWrite : .write) { request, _ in
      super.save(to: url, ofType: type, for: operation) { error in
        self.snapshot = nil
        self.finish(request)
        completionHandler(error)
      }
    }
  }

  override func canAsynchronouslyWrite(
    to _: URL, ofType _: String, for _: NSDocument.SaveOperationType
  ) -> Bool { true }

  // The token says which edits this save covers, so take the snapshot in the same turn.
  override func changeCountToken(for operation: NSDocument.SaveOperationType) -> Any {
    if running.contains(where: { [.write, .autosaveWrite].contains($0.step) }) {
      snapshot = Result { try take() }
    }
    return super.changeCountToken(for: operation)
  }

  override nonisolated func write(
    to url: URL, ofType _: String, for operation: NSDocument.SaveOperationType,
    originalContentsURL saved: URL?
  ) throws {
    guard let write = try snapshot?.get() else { throw CocoaError(.userCancelled) }
    // The main thread can change both locations once it runs again.
    let old = saved ?? fileURL ?? autosavedContentsFileURL
    unblockUserInteraction()
    try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
    // These replace the package that they read. A first save copies from the draft.
    let replaces = operation != .saveAsOperation && operation != .saveToOperation
    let package = ExactDocumentPackage(url: url, saved: old, linked: replaces)
    let finished = DispatchSemaphore(value: 0)
    nonisolated(unsafe) var failure: Error?
    Task.detached {
      do { try await write(package) } catch { failure = error }
      finished.signal()
    }
    finished.wait()
    if let failure { throw failure }
  }
}

/// A document whose draft AppKit keeps until the first save.
private final class ExactDraftDocument: ExactPackageDocument {
  override class var autosavesDrafts: Bool { true }

  override nonisolated func read(from url: URL, ofType type: String) throws {
    guard Thread.isMainThread else { throw CocoaError(.userCancelled) }
    try MainActor.assumeIsolated {
      guard let reader, type == fileType else { throw CocoaError(.fileReadUnknown) }
      try reader.read(from: url)
    }
  }

  @objc func newPackage(_ sender: Any?) {
    if let fileType { openWindow(ExactDocumentController.Opening(fileType, nil)) }
  }

  private func openWindow(_ opening: ExactDocumentController.Opening) {
    guard let host = NSDocumentController.shared as? ExactDocumentController,
      editor?.newDocumentWindow(prepare: { host.prepare($0, opening) }) != nil
    else {
      presentError(CocoaError(.featureUnsupported))
      return
    }
  }

  @objc func duplicatePackage(_ sender: Any?) {
    guard let fileType,
      let suffix = fileNameExtension(forType: fileType, saveOperation: .saveToOperation)
    else { return }
    let copy = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
      .appendingPathExtension(suffix)
    let opening = ExactDocumentController.Opening(fileType, copy)
    // Save To takes the queued snapshot without moving the original or clearing its edits.
    save(to: copy, ofType: fileType, for: .saveToOperation) { error in
      if let error { self.presentError(error) } else { self.openWindow(opening) }
    }
  }

  override func validateMenuItem(_ item: NSMenuItem) -> Bool {
    switch item.action {
    case #selector(newPackage), #selector(duplicatePackage): return true
    case #selector(revertPackage): return canRevert
    default: return super.validateMenuItem(item)
    }
  }

  @objc func revertPackage(_ sender: Any?) { confirmRevert() }
}

/// Quitting reviews the documents that AppKit knows are edited. An edit can still be on its way.
public final class ExactDocumentController: NSDocumentController {
  private var packages: [ExactPackageDocument] {
    documents.compactMap { $0 as? ExactPackageDocument }
  }

  fileprivate final class Opening {
    let type: String
    var copyURL: URL?
    init(_ type: String, _ url: URL?) {
      self.type = type
      copyURL = url
    }
    deinit {
      if let copyURL { try? FileManager.default.removeItem(at: copyURL) }
    }
  }
  fileprivate let openings = NSMapTable<NSWindow, Opening>.weakToStrongObjects()

  fileprivate func prepare(_ window: NSWindow, _ opening: Opening) {
    openings.setObject(opening, forKey: window)
    NotificationCenter.default.addObserver(
      self, selector: #selector(abandon), name: NSWindow.willCloseNotification, object: window)
  }

  @objc private func abandon(_ note: Notification) {
    if let window = note.object as? NSWindow { clearOpening(window) }
  }

  fileprivate func clearOpening(_ window: NSWindow) {
    NotificationCenter.default.removeObserver(
      self, name: NSWindow.willCloseNotification, object: window)
    openings.removeObject(forKey: window)
  }

  public static func installPackageCommands(in file: NSMenu, title: (String) -> String) {
    func add(_ name: String, _ action: Selector, _ key: String = "") {
      let item = file.addItem(withTitle: title(name), action: action, keyEquivalent: key)
      item.representedObject = ExactDraftDocument.self
    }
    add("New", #selector(ExactDraftDocument.newPackage), "n")
    add("Duplicate", #selector(ExactDraftDocument.duplicatePackage))
    add("Revert to Saved…", #selector(ExactDraftDocument.revertPackage))
  }

  fileprivate let folder = FileManager.default
    .urls(for: .autosavedInformationDirectory, in: .userDomainMask)[0]
    .appendingPathComponent("\(Bundle.main.bundleIdentifier ?? "app") drafts")

  /// The drafts that wait for a window. The one that was edited last comes last.
  fileprivate lazy var drafts: [URL] = {
    let key = URLResourceKey.contentModificationDateKey
    let found = try? FileManager.default.contentsOfDirectory(
      at: folder, includingPropertiesForKeys: [key], options: .skipsHiddenFiles)
    func edited(_ url: URL) -> Date {
      (try? url.resourceValues(forKeys: [key]))?.contentModificationDate ?? .distantPast
    }
    return (found ?? []).sorted { edited($0) < edited($1) }
  }()

  /// AppKit hands back each draft before a window can take it, and deletes one that gets no
  /// document. A document without a window would block quitting, so the draft moves away instead.
  public override func reopenDocument(
    for url: URL?, withContentsOf draft: URL, display: Bool,
    completionHandler: @escaping (NSDocument?, Bool, Error?) -> Void
  ) {
    guard url == nil else {
      return super.reopenDocument(
        for: url, withContentsOf: draft, display: display, completionHandler: completionHandler)
    }
    do {
      try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
      let place = folder.appendingPathComponent(UUID().uuidString)
      try FileManager.default.moveItem(
        at: draft, to: place.appendingPathExtension(draft.pathExtension))
      completionHandler(nil, false, nil)
    } catch {
      completionHandler(nil, false, error)
    }
  }

  public override var hasEditedDocuments: Bool { !packages.isEmpty || super.hasEditedDocuments }

  public override func reviewUnsavedDocuments(
    withAlertTitle title: String?, cancellable: Bool, delegate: Any?,
    didReviewAllSelector: Selector?, contextInfo: UnsafeMutableRawPointer?
  ) {
    func review(_ rest: ArraySlice<ExactPackageDocument>) {
      guard let document = rest.first else {
        return super.reviewUnsavedDocuments(
          withAlertTitle: title, cancellable: cancellable, delegate: delegate,
          didReviewAllSelector: didReviewAllSelector, contextInfo: contextInfo)
      }
      document.afterEdits { ready in
        if ready { return review(rest.dropFirst()) }
        explainOpenWindow()
        reply(self, delegate, didReviewAllSelector, false, contextInfo)
      }
    }
    review(packages[...])
  }
}

@MainActor private func explainOpenWindow() {
  let alert = NSAlert()
  alert.messageText = "The edit is still in progress"
  alert.informativeText = "Finish typing and let the current save complete before closing."
  alert.runModal()
}

/// Send the answer that AppKit's document callbacks expect.
@MainActor private func reply(
  _ sender: AnyObject, _ delegate: Any?, _ selector: Selector?, _ yes: Bool,
  _ info: UnsafeMutableRawPointer?
) {
  guard let delegate = delegate as? NSObject, let selector else { return }
  typealias Reply =
    @convention(c) (
      NSObject, Selector, AnyObject, Bool, UnsafeMutableRawPointer?
    ) -> Void
  unsafeBitCast(delegate.method(for: selector), to: Reply.self)(
    delegate, selector, sender, yes, info)
}
