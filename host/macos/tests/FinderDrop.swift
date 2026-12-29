import AppKit

let macCoreOffMain = false

struct ExactSceneDropTarget {
  let node: UInt32
  let type_end: Int
  let drag_enter = 1, drag_over = 1, drag_leave = 1
}
struct ExactSceneHeader { let session: UInt64 = 1, generation: UInt32 = 1, revision = 1 }
struct ExactSceneTarget { let revision: Int, node: UInt32, generation: UInt32 }
struct ExactSceneEffect { let interactive = 1 }
struct Node { var generation: UInt32 = 1, flags: UInt32 = 0 }
enum SceneFlag { static let disabled: UInt32 = 1 }
enum SceneTable: UInt32 { case droptarget, effect }
enum SceneNativeEvent: UInt32 {
  case localenter, localover, localleave, localdrop, localdroppreviewed, fileerror
}

final class Snapshot {
  let header = ExactSceneHeader()
  var policy = NSData(data: Data("x-exact/file".utf8))
  var raw: Snapshot { self }
  var target: Node? = Node()
  func row<T>(_ id: UInt32, _ table: SceneTable) -> T? {
    table == .droptarget && (id == 7 || id == 9)
      ? ExactSceneDropTarget(node: id, type_end: policy.length) as? T : nil
  }
  func node(_ id: UInt32) -> Node? { target }
  func inert(_ id: UInt32) -> Bool { false }
  func acceptsTarget(_: UInt32, generation _: UInt32) -> Bool { false }
}
func exact_snapshot_side_text(_ scene: Snapshot, _ table: UInt32, _ id: UInt64, _ count: inout Int)
  -> UnsafePointer<UInt8>?
{
  count = scene.policy.length
  return scene.policy.bytes.assumingMemoryBound(to: UInt8.self)
}

final class SceneBoxView: NSView {
  var nodeId: UInt32 = 7
  func enclosingSessionView() -> SessionView? { superview as? SessionView }
}
@MainActor func macSidebarDropPath(
  _: SessionView, _: NSPoint, _: NSView, _: Snapshot, _: LocalLinkTransfer, commit: Bool
) -> DropPath? { nil }
func macLocalTransfer(_ sender: NSDraggingInfo?) -> LocalLinkTransfer? { nil }
func registerPickedFiles(_ view: SessionView, _ directory: URL, _ paths: [(String, String)]) -> Bool
{
  view.registered.append(directory.lastPathComponent)
  return false
}
func forgetPickedFiles(_ view: SessionView, _ directory: URL) {
  view.registered.removeAll { $0 == directory.lastPathComponent }
}
final class AppRoutePane: NSView {}
final class MacRouteSheet: NSWindow {
  weak var host: SessionView?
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
@MainActor func postAppNativeEventWithRequest(
  _ host: SessionView, _ target: ExactSceneTarget, _ kind: UInt32, _ request: UInt64,
  _ wire: String, _ scene: Snapshot
) -> Bool {
  precondition(target.node == 7)
  let event = SceneNativeEvent(rawValue: kind)!
  if event == .fileerror { precondition(wire.isEmpty) }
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
  if url.lastPathComponent == "held"
    || url.lastPathComponent == "deck.csv"
      && url.deletingLastPathComponent().lastPathComponent == "first"
  {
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
    host.localLinkDrop(drag, commit: commit) == .copy
  }
  drag.offer([a])
  precondition(accepts())
  precondition(host.events == [.localenter, .localover])
  precondition(host.values.allSatisfy { $0.hasPrefix("Files\n") && $0.hasSuffix("\n") })
  let reads = drag.reads
  drag.draggingLocation.x += 1
  precondition(accepts() && drag.reads == reads, "A move read the files again")
  let other = SessionView(frame: frame)
  let second = MacRouteSheet(
    contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
  second.host = other
  let pane = AppRoutePane(frame: frame)
  second.contentView = pane
  pane.addSubview(other)
  let sibling = SceneBoxView(frame: frame)
  other.addSubview(sibling)
  other.views[7] = sibling
  drag.draggingDestinationWindow = second
  precondition(other.localLinkDrop(drag, commit: false) == .copy)
  pane.draggingEnded(drag)
  precondition(other.events.last == .localleave && host.events.last == .localover)
  // Reuse the sequence number to detect a retained pasteboard offer.
  let afterEnd = drag.reads
  precondition(other.localLinkDrop(drag, commit: false) == .copy)
  precondition(drag.reads > afterEnd, "The sheet kept the previous drag's files")
  pane.draggingEnded(drag)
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

  @MainActor func waitFor(line: Int = #line, _ done: () -> Bool) {
    let deadline = Date(timeIntervalSinceNow: 5)
    while !done() {
      precondition(Date() < deadline, "Timed out at line \(line): \(host.events)")
      RunLoop.main.run(mode: .default, before: Date(timeIntervalSinceNow: 0.05))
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
  waitFor { host.events.last == .fileerror }
  host.events.removeAll()
  release([a, denied])
  waitFor { host.events.count == 4 }
  precondition(host.events == [.localenter, .localover, .localleave, .fileerror])
  let partial = try selections()
  precondition(partial.isEmpty && !host.events.contains(.localdroppreviewed))

  let csv = folder.appendingPathComponent("ROWS.CSV")
  let book = folder.appendingPathComponent("book.epub")
  let unknown = folder.appendingPathComponent("README")
  for url in [csv, book, unknown] { try Data(url.lastPathComponent.utf8).write(to: url) }
  @MainActor func filter(_ types: String) { host.snapshot!.policy = NSData(data: Data(types.utf8)) }
  let beforeFilter = host.events
  filter("text/csv,.csv")
  for urls in [[book], [csv, book]] {
    drag.offer(urls)
    precondition(!accepts() && !accepts(true) && host.events == beforeFilter)
  }
  drag.offer([csv])
  filter(".epub")
  precondition(!accepts())
  filter(".csv")
  precondition(accepts())
  host.exitLocalDrag(drag)
  filter("text/csv")
  drag.offer([unknown])
  precondition(accepts() && !accepts(true) && host.events.last == .localleave)
  drag.offer(Array(repeating: csv, count: 200) + [book])
  precondition(accepts() && !accepts(true), "Every type must match before copying")
  let empty = try selections()
  precondition(empty.isEmpty && host.events.filter { $0 == .fileerror }.count == 1)

  // Finder can name a file by reference. That URL has neither a name nor an extension.
  // Swift would turn the result of a direct call back into a path.
  func reference(_ url: URL) -> String {
    let made = (url as NSURL).perform(#selector(NSURL.fileReferenceURL))!
    let link = made.takeUnretainedValue() as! NSURL
    precondition(link.isFileReferenceURL() && !link.absoluteString!.contains(url.lastPathComponent))
    return link.absoluteString!
  }
  for types in [".csv", "text/csv,.csv"] {
    filter(types)
    for wrong in [[book], [csv, book], [folder]] {
      let heard = host.events
      drag.offer(strings: wrong.map(reference))
      precondition(!accepts() && !accepts(true) && host.events == heard, "Took \(wrong)")
    }
    drag.offer(strings: [reference(csv)])
    precondition(accepts() && accepts(true), "\(types) refused a file reference")
    host.draggingEnded(drag)
    let named = try drops().map(contents)
    precondition(named == ["ROWS.CSV"] && host.values.last!.contains("\0ROWS.CSV\0text/csv\0"))
    host.events.removeAll()
  }
  filter("x-exact/file")
  for strings in [[reference(folder)], [reference(csv), nil], [nil]] {
    drag.offer(strings: strings)
    precondition(!accepts() && !accepts(true) && host.events.isEmpty)
  }

  // A file that is gone has no type to refuse. Its copy fails.
  filter("text/csv")
  let gone = folder.appendingPathComponent("gone")
  try Data("gone".utf8).write(to: gone)
  let goneReference = reference(gone)
  try manager.removeItem(at: gone)
  for string in [gone.absoluteString, goneReference] {
    host.events.removeAll()
    drag.offer(strings: [string])
    precondition(accepts() && accepts(true), "A missing file was refused without an error")
    host.draggingEnded(drag)
    waitFor { host.events.count == 4 }
    precondition(host.events == [.localenter, .localover, .localleave, .fileerror])
  }
  host.events.removeAll()

  release([csv])
  let first = try drops().map(contents)
  precondition(first == ["ROWS.CSV"])
  filter("x-exact/file")
  drag.draggingSource = box
  release([b, a])
  drag.draggingSource = nil
  let ordered = try drops().map(contents)
  precondition(ordered == ["b.txt", "a.txt"])

  // A drop that the session refuses leaves no file behind.
  host.refusesDrops = true
  release([a])
  waitFor { host.events.last == .localleave && host.registered.count == 4 }
  waitFor { (try? selections())?.count == 4 }
  host.refusesDrops = false

  // A newer drag ends the preview of a drop that is still copying. The older
  // copy can report its failure without ending the new preview.
  let held = folder.appendingPathComponent("held")
  try Data("held".utf8).write(to: held)
  host.events.removeAll()
  release([held, denied])
  waitFor { copyStarted.wait(timeout: .now()) == .success }
  drag.offer([b])
  precondition(accepts())
  copyMayEnd.signal()
  waitFor { host.events.last == .fileerror }
  precondition(accepts(true))
  let newer = try drops().map(contents)
  precondition(newer == ["b.txt"])
  precondition(
    host.events == [
      .localenter, .localover, .localleave, .localenter, .localover, .fileerror,
      .localdroppreviewed,
    ])

  // Scroll B under the release point while A's first file is still copying.
  let clip = NSClipView(frame: frame)
  let rows = NSView(frame: NSRect(x: 0, y: 0, width: frame.width, height: 220))
  clip.documentView = rows
  host.addSubview(clip)
  rows.addSubview(box)
  let next = SceneBoxView(frame: frame.offsetBy(dx: 0, dy: 120))
  next.nodeId = 9
  rows.addSubview(next)
  host.views[9] = next
  let pair = try ["first", "second"].map { name in
    let parent = folder.appendingPathComponent(name)
    try manager.createDirectory(at: parent, withIntermediateDirectories: false)
    let url = parent.appendingPathComponent("deck.csv")
    try Data(name.utf8).write(to: url)
    return url
  }
  host.events.removeAll()
  filter("text/csv,.csv")
  release(pair)
  waitFor { copyStarted.wait(timeout: .now()) == .success }
  clip.scroll(to: NSPoint(x: 0, y: 120))
  precondition(host.contentHit(at: drag.draggingLocation) === next)
  copyMayEnd.signal()
  waitFor { host.events.last != .localover }
  precondition(host.events == [.localenter, .localover, .localdroppreviewed], "Lost A's drop")
  let paths = drops()
  let copied = try paths.map(contents)
  precondition(Set(paths).count == 2 && copied == ["first", "second"])
  clip.scroll(to: NSPoint(x: 0, y: 90))
  drag.offer(pair)
  precondition(!accepts() && !accepts(true), "The gap took the drop")
  clip.scroll(to: .zero)
  filter("x-exact/file")
  release([held])
  waitFor { copyStarted.wait(timeout: .now()) == .success }
  host.snapshot!.target!.generation += 1
  copyMayEnd.signal()
  waitFor { (try? selections())?.count == 6 }
  precondition(host.events.filter { $0 == .localdroppreviewed }.count == 1)
  clip.removeFromSuperview()
  host.addSubview(box)

  // A session that closes during the copy gets no drop and keeps no file.
  let closing = folder.appendingPathComponent("closing.app")
  other.importedFiles = MacImportedFiles(root: closing)
  drag.draggingDestinationWindow = second
  drag.offer([held])
  precondition(other.localLinkDrop(drag, commit: false) == .copy)
  precondition(other.localLinkDrop(drag, commit: true) == .copy)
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
  waitFor { host.events.last == .localleave && (try? selections())?.count == 6 }
  precondition(host.events.filter { $0 == .localdroppreviewed }.count == 1)
  // Files are removed off the main thread, and a quit waits for them.
  host.addSubview(box)
  host.views[7] = box
  release(Array(repeating: a, count: 500))
  _ = drops()

  // Finder's file type can identify a file without a filename extension.
  let picture = folder.appendingPathComponent("Picture")
  try Data("picture".utf8).write(to: picture)
  try manager.setAttributes(
    [.hfsTypeCode: NSHFSTypeCodeFromFileType("'PNGf'")], ofItemAtPath: picture.path)
  filter("image/*")
  release([picture])
  let images = try drops().map(contents)
  precondition(images == ["picture"] && host.values.last!.contains("\0image/png\0"))

  let removed = removals.load()
  atexit_b {
    precondition(removals.load() == removed + 8)
    precondition((try? manager.contentsOfDirectory(atPath: picked.path)) == [])
    try? manager.removeItem(at: folder)
  }
  host.importedFiles.close()
}
