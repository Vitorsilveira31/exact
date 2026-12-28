import AppKit
@_spi(Picker) import ExactAppModules
import ExactModules
import PhotosUI
import UniformTypeIdentifiers

final class Page: NSItemProvider {
  let url: URL?
  let progress = Progress()
  init(_ url: URL?) {
    self.url = url
    super.init()
  }
  required init?(coder: NSCoder) { fatalError() }
  override func hasItemConformingToTypeIdentifier(_ typeIdentifier: String) -> Bool {
    typeIdentifier == UTType.image.identifier
  }
  override func loadFileRepresentation(
    forTypeIdentifier typeIdentifier: String,
    completionHandler: @escaping @Sendable (URL?, Error?) -> Void
  ) -> Progress {
    if let url { completionHandler(url, nil) }
    return progress
  }
}

@MainActor final class Reader {
  let window = NSWindow(
    contentRect: NSRect(x: 0, y: 0, width: 600, height: 480),
    styleMask: [.titled], backing: .buffered, defer: false)
  let host: ExactSDKHost
  let module = ExactPhotosModule(context: ExactModuleContext())
  let call: CallContext

  init(_ id: UInt64) {
    window.isReleasedWhenClosed = false
    window.makeKeyAndOrderFront(nil)
    host = ExactSDKHost(anchor: window.contentView!)
    call = CallContext(
      sessionId: id, generation: 1, owner: 1, requestId: 1,
      origin: .userGesture, userActivation: true, foreground: true)
    host.begin(call) { true }
    host.bind(module.context, call, grants: [])
  }

  func start() async throws -> (Task<[PhotoAsset], Error>, ExactPhotosPickerDelegate) {
    let task = Task { try await module.pickMedia(context: call, args: .init()) }
    let deadline = ContinuousClock.now + .seconds(8)
    while window.attachedSheet == nil && ContinuousClock.now < deadline {
      try await Task.sleep(for: .milliseconds(50))
    }
    guard let picker = window.attachedSheet?.contentViewController as? PHPickerViewController,
      let delegate = picker.delegate as? ExactPhotosPickerDelegate
    else {
      task.cancel()
      _ = try await task.value
      fatalError("Missing picker")
    }
    return (task, delegate)
  }

  func close() {
    host.close()
    window.close()
  }
}

// Background test runners cannot take focus from another app.
final class ForegroundApp: NSApplication {
  override var isActive: Bool { true }
}

@main struct Windows {
  @MainActor static func main() {
    let app = ForegroundApp.shared
    Task {
      do { try await check() } catch { fatalError(String(describing: error)) }
      exit(0)
    }
    app.run()
  }

  @MainActor static func check() async throws {
    let a = Reader(1)
    let url = FileManager.default.temporaryDirectory.appendingPathComponent(
      UUID().uuidString + ".png")
    defer { try? FileManager.default.removeItem(at: url) }
    let bytes = Data([1, 2, 3])
    try bytes.write(to: url)
    let page = ExactPhotosSelection(provider: Page(url), assetIdentifier: nil)
    let (first, picker) = try await a.start()
    let sheet = a.window.attachedSheet
    a.window.contentView!.subviews = [NSTableView()]
    precondition(a.host.retireDetachedPresentation() == nil && a.window.attachedSheet === sheet)
    let b = Reader(2)
    precondition(b.window.attachedSheet == nil)
    let other = Reader(3)
    let (visible, _) = try await other.start()
    precondition(a.window.attachedSheet === sheet)
    other.close()
    do {
      _ = try await visible.value
      fatalError("Closed picker returned a selection")
    } catch ModuleCallError.cancelled {}
    precondition(a.window.attachedSheet === sheet && b.window.attachedSheet == nil)
    b.window.makeKeyAndOrderFront(nil)
    let slow = Page(nil)
    picker.finish([page, ExactPhotosSelection(provider: slow, assetIdentifier: nil)])
    let staged = FileManager.default.enumerator(
      at: a.module.directory,
      includingPropertiesForKeys: nil)!.compactMap { $0 as? URL }.first {
        $0.lastPathComponent == "picked-1.png"
      }!
    a.close()
    do {
      _ = try await first.value
      fatalError("Closed window returned a selection")
    } catch ModuleCallError.cancelled {}
    precondition(!FileManager.default.fileExists(atPath: staged.path))
    precondition(slow.progress.isCancelled && b.window.attachedSheet == nil)
    let (second, next) = try await b.start()
    next.finish([page])
    let assets = try await second.value
    let path = assets[0].path!
    precondition(path.hasPrefix("app:/tmp/picked/"))
    let scanner = ExactModuleContext()
    let call = CallContext(
      sessionId: 2, generation: 1, owner: 1, requestId: 2,
      origin: .app, userActivation: false, foreground: true)
    b.host.begin(call) { true }
    b.host.bind(scanner, call, grants: ["fs.read"])
    let data = try await scanner.readFile(path, for: call)
    let copy = try await scanner.withFile(path, for: call) { try Data(contentsOf: $0) }
    precondition(data == bytes && copy == bytes)
    b.host.pickedFileArguments(try JSONEncoder().encode(["path": path]), for: call)
    try await scanner.releasePickedFile(path, for: call)
    do {
      _ = try await scanner.readFile(path, for: call)
      fatalError("Released photo is still readable")
    } catch is CocoaError {}
    b.close()
  }
}
