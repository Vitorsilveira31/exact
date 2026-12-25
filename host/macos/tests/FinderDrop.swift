import AppKit

struct ExactSceneDropTarget {
  let node: UInt32 = 7
  let type_end = 12
  let drag_enter = 1, drag_over = 1, drag_leave = 1
}
struct ExactSceneHeader { let session = 1, generation = 1, revision = 1 }
struct ExactSceneTarget { let revision: Int, node: UInt32, generation: UInt32 }
struct ExactSceneEffect { let interactive = 1 }
struct Node { var generation: UInt32 = 1, flags: UInt32 = 0 }
enum SceneFlag { static let disabled: UInt32 = 1 }
enum SceneTable: UInt32 { case droptarget, effect }
enum SceneNativeEvent: UInt32 {
  case localenter, localover, localleave, localdrop, localdroppreviewed
}

final class Snapshot {
  let header = ExactSceneHeader()
  let policy = NSData(data: Data("x-exact/file".utf8))
  var raw: Snapshot { self }
  var target: Node? = Node()
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    table == .droptarget && id == 7 ? ExactSceneDropTarget() as? T : nil
  }
  func node(_ id: UInt32) -> Node? { target }
  func inert(_ id: UInt32) -> Bool { false }
}
func exact_snapshot_side_text(_ scene: Snapshot, _ table: UInt32, _ id: UInt64, _ count: inout Int)
  -> UnsafePointer<UInt8>?
{
  count = scene.policy.length
  return scene.policy.bytes.assumingMemoryBound(to: UInt8.self)
}

final class SceneBoxView: NSView {
  let nodeId: UInt32 = 7
  func enclosingSessionView() -> SessionView? { superview as? SessionView }
}
func macLocalTransfer(_ sender: NSDraggingInfo?) -> LocalLinkTransfer? { nil }
func registerMacFiles(_ view: SessionView, _ files: PickedFiles, _ count: Int) -> Bool {
  view.registered.append(files.directory.lastPathComponent)
  return false
}
func forgetMacFiles(_ view: SessionView, _ files: PickedFiles) {
  view.registered.removeAll { $0 == files.directory.lastPathComponent }
}
final class SessionView: NSView {
  var views: [UInt32: NSView] = [:]
  var snapshot: Snapshot? = Snapshot()
  var session: SessionView? { self }
  let fileDrops = MacFileDrops()
  var importedFiles = MacImportedFiles()
  var retired = false
  var events: [SceneNativeEvent] = []
  var values: [String] = []
  var registered: [String] = []
  var refusesDrops = false
  func activePointerRoot(in window: NSWindow?) -> NSView? { window?.contentView }
  func contentHit(at point: NSPoint) -> NSView? { hitTest(point) }
  func take() {}
}
@MainActor func postAppNativeEvent(
  _ host: SessionView, _ target: ExactSceneTarget, _ kind: UInt32, _ wire: String, _ scene: Snapshot
) -> Bool {
  precondition(target.node == 7)
  let event = SceneNativeEvent(rawValue: kind)!
  if event == .localdrop || event == .localdroppreviewed {
    precondition(
      host.registered.last.map(wire.contains) == true, "The drop came before its files")
    if host.refusesDrops { return false }
  }
  host.events.append(event)
  host.values.append(wire)
  return true
}
func flushAppScrollReports(_ host: SessionView, beforeDrop: Bool) -> Bool { true }
func macFieldNodeId(_ view: NSView) -> UInt32? { view is NSTextField ? 8 : nil }
func macScrollDocumentContainer(_ view: NSView) -> NSView? { nil }
func macScrollDocumentNode(_ view: NSView) -> UInt32? { nil }

let copyStarted = DispatchSemaphore(value: 0)
let copyMayEnd = DispatchSemaphore(value: 0)
func copyForTest(_ url: URL, _ destination: URL) throws {
  precondition(!Thread.isMainThread)
  if url.lastPathComponent == "denied" { throw CocoaError(.fileReadNoPermission) }
  try FileManager.default.copyItem(at: url, to: destination)
  if url.lastPathComponent == "held" {
    copyStarted.signal()
    copyMayEnd.wait()
  }
}

final class Removals: @unchecked Sendable {
  private let lock = NSLock()
  private var count = 0
  func load() -> Int { lock.withLock { count } }
  func remove(_ directory: URL) {
    precondition(!Thread.isMainThread)
    lock.withLock { count += 1 }
    try? FileManager.default.removeItem(at: directory)
  }
}
let removals = Removals()

try MainActor.assumeIsolated {
  _ = NSApplication.shared
  let frame = NSRect(x: 0, y: 0, width: 120, height: 100)
  let window = NSWindow(
    contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
  let host = SessionView(frame: frame)
  window.contentView = host
  let box = SceneBoxView(frame: frame)
  host.addSubview(box)
  host.views[7] = box
  let drag = FileDrag()
  drag.draggingDestinationWindow = window
  defer { drag.draggingPasteboard.releaseGlobally() }
  let manager = FileManager.default
  let folder = manager.temporaryDirectory.appendingPathComponent(UUID().uuidString)
  try manager.createDirectory(at: folder, withIntermediateDirectories: false)
  let a = folder.appendingPathComponent("a.txt")
  let b = folder.appendingPathComponent("b.txt")
  let denied = folder.appendingPathComponent("denied")
  for url in [a, b, denied] { try Data(url.lastPathComponent.utf8).write(to: url) }
  @MainActor func accepts(_ commit: Bool = false) -> Bool {
    host.localLinkDrop(drag, commit: commit) == true
  }
  drag.offer([a])
  precondition(accepts())
  precondition(host.events == [.localenter, .localover])
  precondition(host.values.allSatisfy { $0.hasPrefix("Files\n") && $0.hasSuffix("\n") })
  let reads = drag.reads
  drag.draggingLocation.x += 1
  precondition(accepts() && drag.reads == reads, "A move read the files again")
  let other = SessionView(frame: frame)
  let second = NSWindow(
    contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
  second.contentView = other
  let sibling = SceneBoxView(frame: frame)
  other.addSubview(sibling)
  other.views[7] = sibling
  drag.draggingDestinationWindow = second
  precondition(other.localLinkDrop(drag, commit: false) == true)
  other.exitLocalDrag(drag)
  precondition(other.events.last == .localleave && host.events.last == .localover)
  drag.draggingDestinationWindow = window
  host.exitLocalDrag(drag)
  precondition(host.events.last == .localleave)
  let editor = NSTextField(frame: frame)
  box.addSubview(editor)
  drag.offer([a])
  let elsewhere = drag.reads
  precondition(host.localLinkDrop(drag, commit: false) == nil)
  precondition(host.localLinkDrop(drag, commit: true) == nil)
  precondition(drag.reads == elsewhere, "A drag away from the target read its files")
  editor.removeFromSuperview()
  let before = host.events
  for urls in [[folder], [b, folder]] {
    drag.offer(urls)
    precondition(!accepts() && !accepts(true) && host.events == before)
  }
  // Hovering asks about 200 items. The copy refuses a folder behind them.
  let many = Array(repeating: a, count: 199)
  drag.offer(many + [folder])
  precondition(!accepts())
  drag.offer(many + [a, folder])
  precondition(accepts())
  host.exitLocalDrag(drag)
  drag.offer([a])
  precondition(accepts())
  drag.draggingSourceOperationMask = []
  precondition(!accepts(true) && host.events.last == .localleave)
  drag.draggingSourceOperationMask = .copy

  @MainActor func waitFor(_ done: () -> Bool) {
    let deadline = Date(timeIntervalSinceNow: 5)
    while !done() {
      precondition(Date() < deadline, "Timed out waiting for file delivery")
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
    }
  }
  @MainActor func release(_ urls: [URL]) {
    drag.offer(urls)
    precondition(accepts() && accepts(true))
    host.draggingEnded(drag)
  }
  @MainActor func drops() -> [String] {
    waitFor { host.events.last == .localdroppreviewed }
    let wire = host.values.last!.split(separator: "\n", maxSplits: 5)
    let fields = wire[5].components(separatedBy: "\0")
    return stride(from: 0, to: fields.count, by: 4).map { fields[$0] }
  }
  let temporary = folder.appendingPathComponent("example.app")
  host.importedFiles = MacImportedFiles(root: temporary)
  let picked = temporary.appendingPathComponent("picked")
  func selections() throws -> [String] { try manager.contentsOfDirectory(atPath: picked.path) }
  func contents(_ path: String) throws -> String {
    precondition(path.hasPrefix("app:/tmp/picked/"))
    let copy = temporary.appendingPathComponent(String(path.dropFirst("app:/tmp/".count)))
    return try String(contentsOf: copy, encoding: .utf8)
  }

  release(many + [a, folder])
  waitFor { host.events.last == .localleave }
  release([a, denied])
  waitFor { host.events.last == .localleave }
  let partial = try selections()
  precondition(partial.isEmpty && !host.events.contains(.localdroppreviewed))

  release([a])
  let first = try drops().map(contents)
  precondition(first == ["a.txt"])
  release([b, a])
  let ordered = try drops().map(contents)
  precondition(ordered == ["b.txt", "a.txt"])

  // A drop that the session refuses leaves no file behind.
  host.refusesDrops = true
  release([a])
  waitFor { host.events.last == .localleave && host.registered.count == 2 }
  waitFor { (try? selections())?.count == 2 }
  host.refusesDrops = false

  // A newer drag ends the preview of a drop that is still copying. The older
  // copy then fails without a word to the target.
  let held = folder.appendingPathComponent("held")
  try Data("held".utf8).write(to: held)
  host.events.removeAll()
  release([held, denied])
  waitFor { copyStarted.wait(timeout: .now()) == .success }
  drag.offer([b])
  precondition(accepts())
  copyMayEnd.signal()
  waitFor { (try? selections())?.count == 2 }
  precondition(accepts(true))
  let newer = try drops().map(contents)
  precondition(newer == ["b.txt"])
  precondition(
    host.events == [
      .localenter, .localover, .localleave, .localenter, .localover, .localdroppreviewed,
    ])

  // A session that closes during the copy gets no drop and keeps no file.
  let closing = folder.appendingPathComponent("closing.app")
  other.importedFiles = MacImportedFiles(root: closing)
  drag.draggingDestinationWindow = second
  drag.offer([held])
  precondition(other.localLinkDrop(drag, commit: false) == true)
  precondition(other.localLinkDrop(drag, commit: true) == true)
  waitFor { copyStarted.wait(timeout: .now()) == .success }
  other.retired = true
  other.importedFiles.close()
  copyMayEnd.signal()
  let abandoned = closing.appendingPathComponent("picked").path
  waitFor { (try? manager.contentsOfDirectory(atPath: abandoned))?.isEmpty == true }
  precondition(!other.events.contains { $0 == .localdrop || $0 == .localdroppreviewed })
  drag.draggingDestinationWindow = window

  let large = folder.appendingPathComponent("large")
  try Data().write(to: large)
  let file = try FileHandle(forWritingTo: large)
  try file.truncate(atOffset: 64 * 1024 * 1024)
  try file.close()
  release([large])
  host.views[7] = nil
  box.removeFromSuperview()
  waitFor { host.events.last == .localleave && (try? selections())?.count == 3 }
  precondition(host.events.filter { $0 == .localdroppreviewed }.count == 1)
  // Files are removed off the main thread, and a quit waits for them.
  host.addSubview(box)
  host.views[7] = box
  release(Array(repeating: a, count: 500))
  _ = try drops()
  let removed = removals.load()
  atexit_b {
    precondition(removals.load() == removed + 4)
    precondition((try? manager.contentsOfDirectory(atPath: picked.path)) == [])
    try? manager.removeItem(at: folder)
  }
  host.importedFiles.close()
}
