import UIKit
import UniformTypeIdentifiers

struct ExactSceneDragOffer {
  var moves: UInt32 = 0
  var drag_start: UInt32 = 0
  var drag_end: UInt32 = 0
  var plain_end: UInt32 = 3
  var html_end: UInt32 = 11
  var type_end: UInt32 = 15
  var data_end: UInt32 = 17
  var assets_end: UInt32 = 17
  var has_pictures: UInt32 = 0
  var lift_shape: UInt32 = 0
  var lift_inset: Float = 0
  var lift_radius: Float = 0
  var lift_ground: UInt32 = 0
}
enum SceneTable: UInt32 { case dragoffer, droptarget }
typealias ExactSceneHeader = (session: UInt64, generation: UInt32, revision: UInt64)
struct ExactSceneDropTarget {
  let node: UInt32
  var type_end: UInt32 = 12
  let drag_enter = 0
  var drag_leave = 0
  var drag_over = 0
}
struct ExactSceneEffect { let interactive = 1 }
enum Effect { case effect }
func exact_snapshot_side_text(_ scene: Snapshot, _ table: UInt32, _ id: UInt64, _ count: inout Int)
  -> UnsafePointer<UInt8>?
{
  if table == SceneTable.droptarget.rawValue {
    count = scene.dropBytes.length
    return scene.dropBytes.bytes.assumingMemoryBound(to: UInt8.self)
  }
  precondition(table == SceneTable.dragoffer.rawValue && id == 9)
  count = scene.bytes.length
  return scene.bytes.bytes.assumingMemoryBound(to: UInt8.self)
}

enum SceneFlag { static let disabled: UInt32 = 2 }
enum Table { case href }
struct ExactSceneNode {
  let node: UInt32 = 9
  var generation: UInt32 = 1
  var flags: UInt32 = 0
}
struct ExactSceneHref {
  var springload: UInt32 = 1
  var external: UInt32 = 0
}
enum SceneNativeEvent: UInt32 {
  case dragstart, dragend, localenter, localover, localleave, localdrop, localdroppreviewed
}
struct ExactSceneTarget {
  let revision: UInt64
  let node: UInt32
  let generation: UInt32
}
final class Snapshot {
  var header = (session: UInt64(2), generation: UInt32(3), revision: UInt64(4))
  func nativeTarget(_ id: UInt32) -> UInt32? { id }
  var raw: Snapshot { self }
  var bytes = Data("山<b>A</b>type42".utf8) as NSData
  var offer: ExactSceneDragOffer? = ExactSceneDragOffer()
  func row(_ id: UInt32, _ table: SceneTable) -> ExactSceneDragOffer? { offer }
  var observeDrops = false
  var dropTargetReads = 0
  var dropBytes = Data("x-exact/test".utf8) as NSData
  func row(_ id: UInt32, _ table: SceneTable) -> ExactSceneDropTarget? {
    dropTargetReads += 1
    return id == 9
      ? ExactSceneDropTarget(
        node: id, drag_leave: observeDrops ? 1 : 0,
        drag_over: observeDrops ? 1 : 0) : nil
  }
  func row(_ id: UInt32, _ table: Effect) -> ExactSceneEffect? { nil }
  var link = ExactSceneHref()
  var published = ExactSceneNode()
  var path = "/first"
  var covered = false
  var pressable = true
  func row(_ id: UInt32, _ table: Table) -> ExactSceneHref? { link }
  func node(_ id: UInt32) -> ExactSceneNode? { published }
  func acceptsTarget(_ id: UInt32, generation: UInt32) -> Bool {
    pressable && id == published.node && generation == published.generation
  }
  func inert(_ id: UInt32) -> Bool { covered }
  func hrefValue(_ id: UInt32) -> String { path }
}
final class SessionView: UIView {
  var tabs: TabBarHost?
  var selection: URL?
  var pendingScroll: (() -> Void)?
  func flushReports() {
    let send = pendingScroll
    pendingScroll = nil
    send?()
  }
  var reader = true
  var refuseDrop = false
  var refuseStart = false
  var actions: [SceneNativeEvent] = []
  var lastValue = ""
  var lastRequest: UInt64 = 0
  func nativeInput(_ id: UInt32, _ kind: SceneNativeEvent, request: UInt64 = 0, value: String = "")
    -> Bool
  {
    precondition(id == 9)
    if refuseDrop && kind == .localdroppreviewed { return false }
    if refuseStart && kind == .dragstart { return false }
    lastRequest = request
    lastValue = value
    actions.append(kind)
    return true
  }
  var snapshot: Snapshot?
  var views: [UInt32: UIView] = [:]
  var presses = 0
  func followHref(_ id: UInt32) -> Bool {
    precondition(id == 9)
    presses += 1
    return true
  }
}

final class HeldDrop: NSObject, UIDropSession, UIDragSession {
  var localContext: Any?
  var external = false
  var localDragSession: UIDragSession? { external ? nil : self }
  var progressIndicatorStyle = UIDropSessionProgressIndicatorStyle.none
  let progress = Progress(totalUnitCount: 1)
  var allowsMoveOperation = false
  let isRestrictedToDraggingApplication = true
  var items = [UIDragItem(itemProvider: NSItemProvider())]
  var point = CGPoint(x: 70, y: 140)
  var locations = 0
  func location(in view: UIView) -> CGPoint {
    locations += 1
    return point
  }
  func hasItemsConforming(toTypeIdentifiers: [String]) -> Bool { false }
  func canLoadObjects(ofClass: NSItemProviderReading.Type) -> Bool { false }
  func loadObjects(
    ofClass: NSItemProviderReading.Type, completion: @escaping ([NSItemProviderReading]) -> Void
  ) -> Progress {
    fatalError("local release requested provider data")
  }
}

@MainActor final class TabBarHost: NSObject {
  struct ItemSpec { let node: UInt32 }
  let currentItems = [ItemSpec(node: 9)]
  weak var sessionView: SessionView?
  let tabController: UITabBarController? = UITabBarController()

  static func attached(to host: SessionView) -> TabBarHost? { host.tabs }
  func tab(at point: CGPoint) -> (ItemSpec, CGRect)? { (currentItems[0], .zero) }

  init(_ host: SessionView) {
    sessionView = host
    super.init()
    let view = tabController!.view!
    view.isHidden = true
    host.addSubview(view)
  }
}

final class RepeatingProvider: NSItemProvider, @unchecked Sendable {
  var source: URL!
  override func loadFileRepresentation(
    forTypeIdentifier typeIdentifier: String,
    completionHandler: @escaping @Sendable (URL?, Error?) -> Void
  ) -> Progress {
    completionHandler(source, nil)
    completionHandler(nil, CocoaError(.fileReadUnknown))
    return Progress(totalUnitCount: 1)
  }
}

@MainActor func registerPickedFiles(
  _ host: SessionView, _ directory: URL, _ paths: [(String, String)]
) -> Bool {
  if !host.reader { return false }
  host.selection = directory
  return true
}
@MainActor func forgetPickedFiles(_ host: SessionView, _ directory: URL) {
  host.selection = nil
}

@MainActor func checkFileDrop(_ host: SessionView, _ destination: UIDropInteraction) {
  let scene = host.snapshot!
  let saved = scene.dropBytes
  scene.pressable = false
  scene.dropBytes = Data("x-exact/file".utf8) as NSData
  let root = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
  try! FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
  defer {
    try? FileManager.default.removeItem(at: root)
    scene.dropBytes = saved
    scene.pressable = true
    host.actions.removeAll()
  }
  let drop = HeldDrop()
  drop.external = true
  var releaseFirst: (() -> Void)?
  drop.items = ["first", "second"].map { name in
    let url = root.appendingPathComponent(name + ".epub")
    try! Data(name.utf8).write(to: url)
    let provider = NSItemProvider()
    provider.registerFileRepresentation(
      forTypeIdentifier: "org.idpf.epub-container", fileOptions: [], visibility: .all
    ) { done in
      if name == "first" {
        DispatchQueue.main.async { releaseFirst = { done(url, false, nil) } }
      } else {
        done(url, false, nil)
      }
      return nil
    }
    return UIDragItem(itemProvider: provider)
  }
  func external(_ items: [UIDragItem]) -> HeldDrop {
    let session = HeldDrop()
    session.external = true
    session.items = items
    return session
  }
  let text = UIDragItem(itemProvider: NSItemProvider(object: "note" as NSString))
  let link = UIDragItem(
    itemProvider: NSItemProvider(object: URL(string: "https://example.org")! as NSURL))
  let html = UIDragItem(
    itemProvider: NSItemProvider(
      item: Data("<b>note</b>".utf8) as NSData, typeIdentifier: "public.html"))
  for snippet in [text, html, link] {
    precondition(!host.dropInteraction(destination, canHandle: external([snippet])), "snippet")
  }
  let suffixes = ["txt", "csv", "json", "md"]
  let documents = suffixes.map { suffix in
    let name = "books." + suffix
    let url = root.appendingPathComponent(name)
    try! Data(suffix.utf8).write(to: url)
    let provider = NSItemProvider()
    provider.suggestedName = name
    provider.registerFileRepresentation(
      forTypeIdentifier: UTType(filenameExtension: suffix)!.identifier,
      fileOptions: [], visibility: .all
    ) { done in
      done(url, false, nil)
      return nil
    }
    return UIDragItem(itemProvider: provider)
  }
  let named = external(documents)
  precondition(host.dropInteraction(destination, canHandle: named), "named text files")
  text.itemProvider.suggestedName = "note.txt"
  text.itemProvider.preferredPresentationStyle = .inline
  precondition(!host.dropInteraction(destination, canHandle: external([text])), "inline text")
  let tab = external([drop.items[1]])
  host.tabs = TabBarHost(host)
  tab.point = CGPoint(x: -1, y: -1)
  scene.observeDrops = true
  let proposal = host.dropInteraction(destination, sessionDidUpdate: tab)
  host.tabs?.tabController?.view.removeFromSuperview()
  host.tabs = nil
  precondition(proposal.operation == .forbidden && host.actions.isEmpty, "native tab")
  scene.observeDrops = false

  let changedDuringScroll = external([drop.items[1]])
  host.pendingScroll = { changedDuringScroll.items = [text] }
  host.dropInteraction(destination, performDrop: changedDuringScroll)
  precondition(changedDuringScroll.locations == 0, "hit tested invalidated transfer")

  let mixed = external([drop.items[1]])
  let changed = FileDrop.transfer(mixed)!
  mixed.items.append(text)
  precondition(
    host.dropInteraction(destination, sessionDidUpdate: mixed).operation == .forbidden, "mixed")
  host.dropInteraction(destination, performDrop: mixed)
  precondition(changed.item.ended, "changed selection")
  let missed = external([drop.items[1]])
  let missing = FileDrop.transfer(missed)!
  host.pendingScroll = { missed.point = CGPoint(x: -1, y: -1) }
  host.dropInteraction(destination, performDrop: missed)
  precondition(missing.item.ended, "missing receiver")
  scene.observeDrops = true
  scene.dropBytes = Data("image/*,.CSV".utf8) as NSData
  for items in [[documents[1], documents[2]], [documents[0]]] {
    let wrong = external(items)
    precondition(host.dropInteraction(destination, sessionDidUpdate: wrong).operation == .forbidden)
    precondition(host.actions.isEmpty)
  }
  let csv = external([documents[1]])
  precondition(host.dropInteraction(destination, sessionDidUpdate: csv).operation == .copy, "CSV")
  host.dropInteraction(destination, sessionDidExit: csv)
  host.actions.removeAll()
  scene.dropBytes = Data(".epub, .json".utf8) as NSData
  precondition(host.dropInteraction(destination, canHandle: drop), "external EPUBs refused")
  precondition(host.dropInteraction(destination, sessionDidUpdate: drop).operation == .copy)
  let active = FileDrop.transfer(drop)!
  host.dropInteraction(destination, performDrop: drop)
  host.dropInteraction(destination, sessionDidEnd: drop)
  func wait(_ transfer: FileDrop, cleaned: Bool = false) {
    let deadline = Date().addingTimeInterval(5)
    let second = transfer.directory.appendingPathComponent("1")
    while Date() < deadline
      && (!transfer.item.ended
        || (cleaned && FileManager.default.fileExists(atPath: transfer.directory.path)))
    {
      if let release = releaseFirst, FileManager.default.fileExists(atPath: second.path) {
        precondition(
          host.actions == (scene.observeDrops ? [.localover] : []) && host.selection == nil,
          "pending preview")
        releaseFirst = nil
        release()
      }
      RunLoop.current.run(until: Date().addingTimeInterval(0.01))
    }
    precondition(transfer.item.ended)
  }
  wait(active)
  precondition(host.actions == [.localover, .localdroppreviewed], "drop order")
  let dir = host.selection!
  defer { try? FileManager.default.removeItem(at: dir) }
  let fields = host.lastValue.split(separator: "\n", maxSplits: 5)[5].split(separator: "\0")
  precondition(fields.count == 8)
  for (index, name) in ["first", "second"].enumerated() {
    precondition(fields[index * 4] == "app:/tmp/picked/\(dir.lastPathComponent)/\(index)")
    precondition(fields[index * 4 + 1] == name + ".epub")
    let data = try! Data(contentsOf: dir.appendingPathComponent(String(index)))
    precondition(data == Data(name.utf8))
  }

  host.actions.removeAll()
  host.selection = nil
  scene.dropBytes = Data("image/*,.CSV".utf8) as NSData
  documents[2].itemProvider.suggestedName = "advertised.csv"
  let disguised = external([documents[1], documents[2]])
  let actual = FileDrop.transfer(disguised)!
  precondition(host.dropInteraction(destination, sessionDidUpdate: disguised).operation == .copy)
  host.dropInteraction(destination, performDrop: disguised)
  wait(actual, cleaned: true)
  documents[2].itemProvider.suggestedName = "books.json"
  precondition(host.actions == [.localover, .localleave] && host.selection == nil)
  precondition(!FileManager.default.fileExists(atPath: actual.directory.path))
  host.actions.removeAll()
  scene.dropBytes = Data("x-exact/file".utf8) as NSData
  let copying = external([drop.items[1]])
  let earlier = FileDrop.transfer(copying)!
  _ = host.dropInteraction(destination, sessionDidUpdate: copying)
  host.dropInteraction(destination, performDrop: copying)
  let newer = external([drop.items[1]])
  _ = host.dropInteraction(destination, sessionDidUpdate: newer)
  precondition(host.actions == [.localover, .localleave, .localover], "overlapping previews")
  wait(earlier)
  precondition(host.actions.last == .localdrop && host.selection == earlier.directory)
  host.dropInteraction(destination, sessionDidExit: newer)
  precondition(host.actions.last == .localleave)
  try! FileManager.default.removeItem(at: earlier.directory)
  host.selection = nil
  host.actions.removeAll()

  let refused = external([drop.items[1]])
  let rejected = FileDrop.transfer(refused)!
  host.refuseDrop = true
  _ = host.dropInteraction(destination, sessionDidUpdate: refused)
  host.dropInteraction(destination, performDrop: refused)
  wait(rejected, cleaned: true)
  precondition(
    host.actions == [.localover, .localleave] && host.selection == nil, "refused preview")
  precondition(!FileManager.default.fileExists(atPath: rejected.directory.path), "refused cleanup")
  host.actions.removeAll()
  host.refuseDrop = false
  scene.observeDrops = false

  host.reader = false
  let metadata = external([drop.items[1]])
  let unowned = FileDrop.transfer(metadata)!
  host.dropInteraction(destination, performDrop: metadata)
  wait(unowned, cleaned: true)
  precondition(host.actions == [.localdrop] && host.selection == nil, "metadata")
  precondition(!FileManager.default.fileExists(atPath: unowned.directory.path), "metadata cleanup")
  host.reader = true
  host.actions.removeAll()

  let url = root.appendingPathComponent("second.epub")
  let textFiles = FileDrop.transfer(named)!
  host.dropInteraction(destination, performDrop: named)
  wait(textFiles)
  precondition(host.selection == textFiles.directory && host.actions == [.localdrop])
  for (index, suffix) in suffixes.enumerated() {
    let data = try! Data(contentsOf: textFiles.directory.appendingPathComponent(String(index)))
    precondition(host.lastValue.contains("books." + suffix) && data == Data(suffix.utf8))
  }
  try! FileManager.default.removeItem(at: textFiles.directory)
  host.selection = nil
  host.actions.removeAll()

  let twice = RepeatingProvider(item: Data() as NSData, typeIdentifier: "public.data")
  twice.source = url
  let repeated = external([UIDragItem(itemProvider: twice), drop.items[1]])
  let once = FileDrop.transfer(repeated)!
  host.dropInteraction(destination, performDrop: repeated)
  wait(once)
  precondition(
    host.selection == once.directory && host.actions == [.localdrop], "duplicate callback")
  try! FileManager.default.removeItem(at: once.directory)
  host.selection = nil
  host.actions.removeAll()

  let remote = URL(string: "file://example.org" + url.path)!
  let foreign = external([
    UIDragItem(
      itemProvider: NSItemProvider(item: remote as NSURL, typeIdentifier: "public.file-url"))
  ])
  let denied = FileDrop.transfer(foreign)!
  host.dropInteraction(destination, performDrop: foreign)
  wait(denied, cleaned: true)
  precondition(host.actions.isEmpty && host.selection == nil, "remote file")

  let provider = NSItemProvider(item: url as NSURL, typeIdentifier: "public.file-url")
  provider.registerDataRepresentation(forTypeIdentifier: "public.data", visibility: .all) { done in
    done(Data("preview".utf8), nil)
    return nil
  }
  let file = external([UIDragItem(itemProvider: provider)])
  precondition(host.dropInteraction(destination, canHandle: file), "file URL")
  let byURL = FileDrop.transfer(file)!
  host.dropInteraction(destination, performDrop: file)
  wait(byURL)
  let bytes = try! Data(contentsOf: byURL.directory.appendingPathComponent("0"))
  precondition(bytes == Data("second".utf8))
  try! FileManager.default.removeItem(at: byURL.directory)
  host.selection = nil
  host.actions.removeAll()
  let stale = external(drop.items)
  let transfer = FileDrop.transfer(stale)!
  host.dropInteraction(destination, performDrop: stale)
  scene.published.generation += 1
  wait(transfer)
  scene.published.generation -= 1
  precondition(host.actions.isEmpty && host.selection == nil)
  precondition(!FileManager.default.fileExists(atPath: transfer.directory.path))

  let unreadable = NSItemProvider()
  unreadable.registerFileRepresentation(
    forTypeIdentifier: "org.idpf.epub-container", fileOptions: [], visibility: .all
  ) { done in
    done(nil, false, CocoaError(.fileReadUnknown))
    return nil
  }
  let failed = external([UIDragItem(itemProvider: unreadable), drop.items[1]])
  let partial = FileDrop.transfer(failed)!
  host.dropInteraction(destination, performDrop: failed)
  wait(partial)
  precondition(host.actions.isEmpty && host.selection == nil)
  precondition(!FileManager.default.fileExists(atPath: partial.directory.path))
}

func namedLinkFiles(_ paths: [String], _ names: [String], _ resources: URL?) -> [LinkPhoto]? {
  guard let resources else { return nil }
  let storage = ExactAppFiles(home: resources.path, mac: nil)
  return LinkPhoto.collection(paths, names, resources, storage)
}

@main
enum Probe {
  @MainActor static func checkReceivingViewport(_ host: SessionView, _ window: UIWindow) {
    let page = UIViewController()
    let content = page.view!
    let destination = UIDropInteraction(delegate: host)
    content.addInteraction(destination)
    let card = UIControl()
    card.tag = 9
    content.addSubview(card)
    let saved = host.views[9]
    host.views[9] = card
    host.snapshot?.observeDrops = true
    defer {
      content.removeFromSuperview()
      host.snapshot?.observeDrops = false
      host.views[9] = saved
      host.actions.removeAll()
    }
    let drop = HeldDrop()
    func check(_ client: CGPoint, _ action: SceneNativeEvent) {
      let numbers = host.lastValue.split(separator: "\n").dropFirst().prefix(4).compactMap {
        Double($0)
      }
      let expected = [Double(client.x), Double(client.y), 35, 18]
      precondition(
        host.actions.last == action && numbers == expected,
        "drop coordinates \(numbers), expected \(expected)")
    }
    func place(_ frame: CGRect, _ inset: CGPoint) {
      content.frame = frame
      card.frame = CGRect(origin: inset, size: CGSize(width: 180, height: 54))
      drop.point = card.convert(CGPoint(x: 35, y: 18), to: window)
    }
    func preview(_ expected: CGPoint) {
      let scene = host.snapshot!
      scene.dropTargetReads = 0
      precondition(host.dropInteraction(destination, sessionDidUpdate: drop).operation == .copy)
      precondition(scene.dropTargetReads == 1, "one receiver took \(scene.dropTargetReads) reads")
      check(expected, .localover)
    }

    let scene = host.snapshot!
    let originalPolicy = scene.dropBytes
    scene.dropBytes = Data("x-exact/*".utf8) as NSData
    let bare = ExactSceneDropTarget(node: 9, type_end: UInt32(scene.dropBytes.length))
    let cardItem = LocalLinkTransfer(type: "x-exact/card", data: "42", origin: (2, 3))
    precondition(cardItem.accepted(by: bare, in: scene), "bare local receiver")
    let other = LocalLinkTransfer(type: "x-exact/card", data: "42", origin: (1, 3))
    precondition(!other.accepted(by: bare, in: scene), "other session")
    precondition(FileDropFilter(bare, in: scene) == nil, "bare file receiver")
    scene.dropBytes = originalPolicy

    // A split column and the other columns share one viewport.
    host.addSubview(content)
    place(CGRect(x: 100, y: 0, width: 230, height: 500), CGPoint(x: 17, y: 29))
    drop.items[0].localObject = LocalLinkTransfer(type: "x-exact/test", data: "42")
    preview(CGPoint(x: 152, y: 47))
    // A sheet can take the hit before the previous interaction sends exit.
    let sheet = UIViewController()
    let cover = sheet.view!
    cover.frame = content.frame
    let blank = UIDropInteraction(delegate: host)
    cover.addInteraction(blank)
    let field = UITextField(frame: cover.bounds)
    cover.addSubview(field)
    defer { cover.removeFromSuperview() }
    for hidden in [true, false] {
      field.isHidden = hidden
      window.addSubview(cover)
      let hit = window.hitTest(drop.point, with: nil)
      precondition(hidden ? hit === cover : hit?.isDescendant(of: field) == true)
      host.actions.removeAll()
      for _ in 0..<2 {
        precondition(host.dropInteraction(blank, sessionDidUpdate: drop).operation == .forbidden)
      }
      precondition(host.actions == [.localleave], "sheet must close the page preview once")
      window.sendSubviewToBack(cover)
      preview(CGPoint(x: 152, y: 47))
      host.dropInteraction(blank, sessionDidExit: drop)
      precondition(host.dropInteraction(blank, sessionDidUpdate: drop).operation == .forbidden)
      precondition(host.actions == [.localleave, .localover], "stale sheet lost the page preview")
    }
    host.dropInteraction(destination, performDrop: drop)
    check(CGPoint(x: 152, y: 47), .localdroppreviewed)

    // A presented controller has its own viewport. Its origin and safe edges
    // can both move between the last hover and the release.
    window.addSubview(content)
    place(CGRect(x: 30, y: 300, width: 290, height: 280), CGPoint(x: 17, y: 29))
    drop.items[0].localObject = LocalLinkTransfer(type: "x-exact/test", data: "42")
    preview(CGPoint(x: 52, y: 47))
    place(CGRect(x: 30, y: 128, width: 290, height: 452), CGPoint(x: 8, y: 61))
    host.dropInteraction(destination, performDrop: drop)
    check(CGPoint(x: 43, y: 79), .localdroppreviewed)

    // A scroll can publish a new exclusion list before the sheet receives the drop.
    let original = scene.dropBytes
    defer { scene.dropBytes = original }
    host.actions.removeAll()
    drop.items[0].localObject = LocalLinkTransfer(type: "x-exact/test", data: "42")
    preview(CGPoint(x: 43, y: 79))
    host.pendingScroll = {
      scene.dropBytes = Data("x-exact/test41\n42\n".utf8) as NSData
    }
    host.dropInteraction(destination, performDrop: drop)
    precondition(host.actions == [.localover, .localleave], "sheet accepted a newly excluded item")
    drop.items[0].localObject = LocalLinkTransfer(type: "x-exact/test", data: "42")
    precondition(host.dropInteraction(destination, sessionDidUpdate: drop).operation == .forbidden)
    host.dropInteraction(destination, performDrop: drop)
    precondition(host.actions == [.localover, .localleave], "duplicate reopened the preview")
    drop.items[0].localObject = LocalLinkTransfer(type: "x-exact/test", data: "420")
    host.dropInteraction(destination, performDrop: drop)
    precondition(host.actions == [.localover, .localleave, .localdrop])
    check(CGPoint(x: 43, y: 79), .localdrop)
  }

  @MainActor static func main() {
    let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 350, height: 600))
    let host = SessionView(frame: window.bounds)
    let root = UIViewController()
    root.view = host
    window.rootViewController = root
    window.isHidden = false
    let scroll = UIScrollView(frame: host.bounds.insetBy(dx: 0, dy: 60))
    scroll.contentSize = CGSize(width: 350, height: 1000)
    host.addSubview(scroll)
    let control = UIControl(frame: CGRect(x: 20, y: 40, width: 200, height: 80))
    let scene = Snapshot()
    host.snapshot = scene
    host.views[9] = control
    scroll.addSubview(control)
    control.tag = 9
    let destination = UIDropInteraction(delegate: host)
    host.addInteraction(destination)
    checkFileDrop(host, destination)
    let drop = HeldDrop()
    func offer() {
      drop.items[0].localObject = LocalLinkTransfer(type: "x-exact/test", data: "42")
    }
    offer()
    host.pendingScroll = { scroll.contentOffset.y = 120 }
    precondition(host.dropInteraction(destination, sessionDidUpdate: drop).operation == .copy)
    precondition(host.pendingScroll != nil)
    host.dropInteraction(destination, performDrop: drop)
    precondition(host.actions.isEmpty, "a pending scroll moved the receiver before release")
    offer()
    host.pendingScroll = { scroll.contentOffset.y = 0 }
    host.dropInteraction(destination, performDrop: drop)
    host.dropInteraction(destination, performDrop: drop)
    precondition(host.actions == [.localdrop])
    offer()
    let oldItem = drop.items[0].localObject as! LocalLinkTransfer
    host.pendingScroll = { offer() }
    host.dropInteraction(destination, performDrop: drop)
    precondition(oldItem.ended && host.actions == [.localdrop])
    host.actions.removeAll()
    host.removeInteraction(destination)
    checkReceivingViewport(host, window)
    let unrelated = UISpringLoadedInteraction { _, _ in }
    control.addInteraction(unrelated)
    func bind() { bindSpringLink(host, control, scene.published) }
    func installed() -> UISpringLoadedInteraction? {
      control.interactions.compactMap { $0 as? UISpringLoadedInteraction }
        .first { $0.interactionBehavior is SpringLink }
    }
    bind()
    let interaction = installed()!
    let behavior = interaction.interactionBehavior as! SpringLink
    bind()
    precondition(installed() === interaction)
    let point = CGPoint(x: 70, y: 140)
    func activate() { behavior.activate(interaction, at: point) }
    activate()
    precondition(host.presses == 1)
    control.isUserInteractionEnabled = false
    activate()
    control.isUserInteractionEnabled = true
    scroll.contentOffset.y = 120
    activate()
    scroll.contentOffset.y = 0
    let overlay = UIView(frame: host.bounds)
    host.addSubview(overlay)
    activate()
    overlay.removeFromSuperview()
    scene.covered = true
    activate()
    scene.covered = false
    scene.published.flags = SceneFlag.disabled
    activate()
    scene.published.flags = 0
    scene.published.generation += 1
    activate()
    scene.published.generation -= 1
    scene.path = "/second"
    activate()
    bind()
    precondition(installed() !== interaction)
    scene.path = "/first"
    activate()
    precondition(host.presses == 1)
    scene.path = "/caf\u{e9}"
    bind()
    let first = installed()!
    let firstBinding = first.interactionBehavior as! SpringLink
    scene.path = "/cafe\u{301}"
    firstBinding.activate(first, at: point)
    precondition(host.presses == 1, "a different UTF-8 path inherited activation")
    bind()
    precondition(installed() !== first)
    scene.link.springload = 0
    bind()
    precondition(installed() == nil)
    scene.link.springload = 1
    bind()
    precondition(installed() != nil)
    bindSpringLink(host, control, nil)
    precondition(installed() == nil && unrelated.view === control)
    func bindLift() { bindDragLink(host, control, scene.published) }
    bindLift()
    let lift = control.interactions.compactMap { $0 as? UIDragInteraction }.first!
    bindLift()
    precondition(lift.isEnabled && lift.view === control)
    func item() -> UIDragItem? { host.linkDragItems(lift, at: point).first }
    let saved = scene.bytes
    scene.bytes = Data("x-exact/test42".utf8) as NSData
    scene.offer = ExactSceneDragOffer(
      moves: 1, drag_end: 2, plain_end: 0, html_end: 0,
      type_end: 12, data_end: 14, assets_end: 14)
    host.addInteraction(destination)
    func beginDrag() -> HeldDrop {
      let drag = HeldDrop()
      drag.items = host.dragInteraction(lift, itemsForBeginning: drag)
      drag.allowsMoveOperation = host.dragInteraction(lift, sessionAllowsMoveOperation: drag)
      return drag
    }
    for allowed in [true, false] {
      let drag = beginDrag()
      precondition(drag.items.count == 1, "private lift")
      precondition(drag.items[0].itemProvider.registeredTypeIdentifiers.isEmpty)
      precondition(host.dragInteraction(lift, sessionIsRestrictedToDraggingApplication: drag))
      precondition(drag.allowsMoveOperation)
      let other = SessionView()
      other.snapshot = scene
      precondition(!other.dropInteraction(destination, canHandle: drag))
      other.dropInteraction(destination, performDrop: drag)
      scene.header.generation += 1
      precondition(!host.dropInteraction(destination, canHandle: drag))
      scene.header.generation -= 1
      scene.dropBytes = Data("x-exact/test42\n".utf8) as NSData
      precondition(
        host.dropInteraction(destination, sessionDidUpdate: drag).operation == .forbidden)
      scene.dropBytes = Data("x-exact/test".utf8) as NSData
      host.dragInteraction(lift, sessionDidMove: drag)
      drag.allowsMoveOperation = allowed
      let proposal = host.dropInteraction(destination, sessionDidUpdate: drag)
      precondition(proposal.operation == (allowed ? .move : .forbidden))
      host.dropInteraction(destination, performDrop: drag)
      host.dropInteraction(destination, performDrop: drag)
      let result = allowed ? String(host.lastRequest) : "none"
      if allowed {
        precondition(host.lastRequest != 0 && host.lastValue.hasPrefix("move\nx-exact/test\n"))
      }
      host.dragInteraction(lift, session: drag, didEndWith: .move)
      host.dragInteraction(lift, session: drag, didEndWith: .move)
      precondition(host.actions == (allowed ? [.localdrop, .dragend] : [.dragend]))
      precondition(host.lastValue == result + "\nx-exact/test")
      host.actions.removeAll()
    }
    scene.observeDrops = true
    if #available(iOS 18, *) {
      let tabs = TabBarHost(host)
      let controller = tabs.tabController!
      defer { controller.view.removeFromSuperview() }
      let tab = UITab(title: "Deck", image: nil, identifier: "deck") { _ in UIViewController() }
      controller.tabs = [tab]
      let drag = beginDrag()
      func operation() -> UIDropOperation {
        tabs.tabBarController(controller, tab: tab, operationForAcceptingItemsFrom: drag)
      }
      precondition(operation() == .move, "a tab must propose the private move")
      drag.allowsMoveOperation = false
      precondition(operation() == .cancel)
      precondition(host.actions == [.localover, .localleave])
      host.actions.removeAll()
    }
    enum Refusal { case update, exit, end, release }
    for event in [Refusal.update, .exit, .end, .release] {
      let drag = beginDrag()
      let transfer = drag.items[0].localObject as! LocalLinkTransfer
      precondition(host.dropInteraction(destination, sessionDidUpdate: drag).operation == .move)
      drag.allowsMoveOperation = false
      switch event {
      case .update:
        precondition(
          host.dropInteraction(destination, sessionDidUpdate: drag).operation == .forbidden)
      case .exit:
        host.dropInteraction(destination, sessionDidExit: drag)
      case .end:
        host.dropInteraction(destination, sessionDidEnd: drag)
      case .release:
        host.dropInteraction(destination, performDrop: drag)
        precondition(transfer.ended, "a refused release must be final")
      }
      precondition(transfer.preview == nil, "a refused move left a preview")
      host.dragInteraction(lift, session: drag, didEndWith: .cancel)
      precondition(
        host.actions == [.localover, .localleave], "a refused move must close its preview")
      host.actions.removeAll()
    }
    let staleSession = beginDrag()
    let staleItem = staleSession.items[0].localObject as! LocalLinkTransfer
    precondition(
      host.dropInteraction(destination, sessionDidUpdate: staleSession).operation == .move)
    scene.header.generation += 1
    host.dropInteraction(destination, sessionDidExit: staleSession)
    precondition(staleItem.preview == nil && host.actions == [.localover])
    scene.header.generation -= 1
    host.actions.removeAll()
    scene.observeDrops = false
    let staleDeck = beginDrag()
    precondition(host.dropInteraction(destination, sessionDidUpdate: staleDeck).operation == .move)
    host.pendingScroll = { scene.published.generation += 1 }
    host.dropInteraction(destination, performDrop: staleDeck)
    precondition(host.actions.isEmpty, "a replacement deck inherited the move")
    scene.published.generation -= 1
    scene.offer?.moves = 0
    let cancelled = beginDrag()
    host.dragInteraction(lift, sessionDidMove: cancelled)
    precondition(!cancelled.allowsMoveOperation)
    precondition(host.dropInteraction(destination, sessionDidUpdate: cancelled).operation == .copy)
    host.dragInteraction(lift, session: cancelled, didEndWith: .cancel)
    precondition(host.lastValue == "none\nx-exact/test")
    host.actions.removeAll()
    host.removeInteraction(destination)
    scene.offer = ExactSceneDragOffer(drag_end: 2)
    scene.bytes = saved
    let exported = beginDrag()
    host.dragInteraction(lift, sessionDidMove: exported)
    host.dragInteraction(lift, session: exported, didEndWith: .copy)
    precondition(host.actions == [.dragend] && host.lastValue == "copy\ntype")
    host.actions.removeAll()
    scene.bytes = Data("Hi!x-exact/test42".utf8) as NSData
    scene.offer?.html_end = 3
    let copy = beginDrag()
    host.dragInteraction(lift, sessionDidMove: copy)
    let publicItem = copy.items[0].localObject as! LocalLinkTransfer
    let other = SessionView()
    let receiver = Snapshot()
    receiver.header.session += 1
    other.snapshot = receiver
    var path = DropPath()
    path.include(9, receiver, publicItem, client: .zero, offset: { .zero })
    precondition(publicItem.commit(path, on: other, scene: receiver))
    precondition(other.actions == [.localdrop] && other.lastRequest == 0)
    host.dragInteraction(lift, session: copy, didEndWith: .copy)
    precondition(host.lastValue == "copy\nx-exact/test", "another session cannot return a receipt")
    scene.bytes = saved
    scene.offer = ExactSceneDragOffer()
    host.actions.removeAll()
    let held = item()!
    let original = control.frame
    scene.offer?.lift_shape = 1
    scene.offer?.lift_inset = -12
    scene.offer?.lift_radius = 27
    scene.offer?.lift_ground = 4
    let preview = host.linkPreview(lift, held)!
    let plate = control.bounds.insetBy(dx: -12, dy: -12)
    let corner = CGPoint(x: plate.minX + 4, y: plate.minY + 4)
    precondition(preview.target.container === host)
    precondition(preview.parameters.visiblePath?.bounds == plate)
    precondition(preview.parameters.visiblePath?.contains(corner) == false)
    precondition(preview.parameters.backgroundColor == .secondarySystemGroupedBackground)
    scroll.contentOffset.y = 25
    scene.offer?.lift_radius = 9
    scene.offer?.lift_ground = 1
    let cancel = host.dragInteraction(lift, previewForCancelling: held, withDefault: preview)!
    precondition(cancel.parameters.visiblePath?.contains(corner) == true)
    precondition(cancel.parameters.backgroundColor == .clear)
    precondition(cancel.target.center.y == preview.target.center.y - 25)
    let strip = UIScrollView(frame: scroll.bounds)
    strip.contentSize = CGSize(width: 700, height: 480)
    scroll.addSubview(strip)
    strip.addSubview(control)
    strip.contentOffset.x = 17
    strip.transform = CGAffineTransform(scaleX: 0.75, y: 0.5)
    let scaled = host.linkPreview(lift, held)!
    let liveCenter = CGPoint(x: control.bounds.midX, y: control.bounds.midY)
    precondition(scaled.target.center == control.convert(liveCenter, to: host))
    precondition(scaled.target.transform == strip.transform)
    strip.transform = CGAffineTransform(scaleX: 0, y: 1)
    precondition(host.linkPreview(lift, held) == nil)
    scroll.addSubview(control)
    strip.removeFromSuperview()
    precondition(control.frame == original)
    scroll.contentOffset.y = 0
    scene.offer?.lift_inset = 40
    precondition(host.linkPreview(lift, held)?.parameters.visiblePath == nil)
    scene.offer = ExactSceneDragOffer()
    scene.published.generation += 1
    precondition(host.linkPreview(lift, held) == nil)
    scene.published.generation -= 1
    let id = scene.published.node
    func actionPair() -> LinkLift? {
      LinkLift(LinkOffer(scene, id)!, host, scene, id, scene.published.generation)
    }
    precondition(actionPair() == nil)
    scene.offer?.drag_start = 1
    scene.offer?.drag_end = 1
    host.refuseStart = true
    let refused = actionPair()!
    refused.begin()
    refused.finish()
    refused.finish()
    precondition(host.actions == [.dragend])
    host.refuseStart = false
    scene.offer?.drag_start = 0
    let endOnly = actionPair()!
    endOnly.begin()
    endOnly.finish()
    precondition(host.actions == [.dragend, .dragend])
    scene.offer?.drag_start = 1
    scene.offer?.drag_end = 0
    let startOnly = actionPair()!
    startOnly.begin()
    startOnly.finish()
    precondition(host.actions == [.dragend, .dragend, .dragstart])
    scene.offer?.drag_end = 1
    host.actions.removeAll()
    let oldSession = actionPair()!
    oldSession.begin()
    scene.header.generation += 1
    precondition(host.linkPreview(lift, held) == nil)
    oldSession.finish()
    precondition(host.actions == [.dragstart])
    host.actions.removeAll()
    // Items that nobody drags change nothing, also when a move arrives after the end.
    let session = HeldDrop()
    session.localContext = actionPair()!
    host.dragInteraction(lift, session: session, didEndWith: .copy)
    host.dragInteraction(lift, sessionDidMove: session)
    host.dragInteraction(lift, session: session, didEndWith: .cancel)
    precondition(host.actions.isEmpty)
    session.localContext = actionPair()!
    host.dragInteraction(lift, sessionDidMove: session)
    host.dragInteraction(lift, sessionDidMove: session)
    scene.header.revision += 1
    host.dragInteraction(lift, session: session, didEndWith: .cancel)
    host.dragInteraction(lift, session: session, didEndWith: .cancel)
    precondition(host.actions == [.dragstart, .dragend])
    let stale = actionPair()!
    stale.begin()
    scene.published.generation += 1
    stale.finish()
    scene.published.generation -= 1
    let replaced = actionPair()!
    scene.header.session += 1
    replaced.begin()
    replaced.finish()
    precondition(host.actions == [.dragstart, .dragend, .dragstart])
    scene.offer = ExactSceneDragOffer()
    scene.covered = true
    precondition(item() == nil)
    scene.covered = false
    scene.offer?.html_end = 99
    precondition(item() == nil)
    scene.offer = ExactSceneDragOffer()
    scroll.contentOffset.y = 120
    precondition(item() == nil)
    scroll.contentOffset.y = 0
    scene.published.generation += 1
    precondition(item() == nil)
    bindLift()
    precondition(lift.view == nil)
    scene.offer = nil
    scene.bytes = NSData()
    bindLift()
    precondition(!control.interactions.contains { $0 is UIDragInteraction })
    precondition((held.localObject as? LocalLinkTransfer)?.data == "42")
    let provider = held.itemProvider
    precondition(provider.hasItemConformingToTypeIdentifier(UTType.plainText.identifier))
    precondition(!provider.registeredTypeIdentifiers.contains("type"))
    var received: Data?
    provider.loadDataRepresentation(forTypeIdentifier: UTType.html.identifier) { bytes, _ in
      DispatchQueue.main.async { received = bytes }
    }
    let deadline = Date(timeIntervalSinceNow: 3)
    while received == nil && Date() < deadline {
      RunLoop.main.run(until: Date(timeIntervalSinceNow: 0.01))
    }
    precondition(received == Data("<b>A</b>".utf8))
    let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    let assets = folder.appendingPathComponent("assets")
    try! FileManager.default.createDirectory(at: assets, withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: folder) }
    let firstBytes = Data("original jpeg".utf8)
    let secondBytes = Data("second png".utf8)
    try! firstBytes.write(to: assets.appendingPathComponent("z.jpg"))
    try! secondBytes.write(to: assets.appendingPathComponent("a b.png"))
    try! FileManager.default.createSymbolicLink(
      at: assets.appendingPathComponent("escape.jpg"),
      withDestinationURL: folder.appendingPathComponent("other.jpg"))
    try! firstBytes.write(to: folder.appendingPathComponent("other.jpg"))
    let sourceScene = Snapshot()
    let picture = "assets%2Fz.jpg\n"
    let markup = "<p>山</p><p><img alt=\"山 src='assets/a b.png'\" src=\"assets/z.jpg\"></p>"
    let textSize = UInt32("山".utf8.count + markup.utf8.count)
    sourceScene.bytes =
      Data(("山" + markup + "type42" + picture + "assets%2Fa%20b.png\n").utf8) as NSData
    sourceScene.offer?.html_end = textSize
    sourceScene.offer?.type_end = textSize + 4
    sourceScene.offer?.data_end = textSize + 6
    sourceScene.offer?.assets_end = UInt32(sourceScene.bytes.length)
    sourceScene.offer?.has_pictures = 1
    let cardOffer = LinkOffer(sourceScene, 9, resources: folder)!
    precondition(cardOffer.localTransfer?.data == "42" && !cardOffer.files)
    @MainActor func album(_ paths: String, _ names: String) -> LinkOffer? {
      sourceScene.bytes = Data((paths + names).utf8) as NSData
      sourceScene.offer = ExactSceneDragOffer(
        plain_end: 0, html_end: 0, type_end: 0, data_end: 0, assets_end: UInt32(paths.utf8.count))
      return LinkOffer(sourceScene, 9, resources: folder)
    }
    let pair = picture + "assets%2Fa%20b.png\n"
    let titles = "%E5%B1%B1\nA%25\n"
    precondition(album(picture, "Peak.jpeg\n")?.photos.first?.name == "Peak.jpeg")
    precondition(album(pair, "one\n") == nil)
    precondition(album(picture, "%2Fbad\n") == nil)
    precondition(album(picture + "assets%2Fmissing.jpg\n", titles) == nil)
    precondition(album("assets%2F..%2Fother.jpg\n", "X\n") == nil)
    precondition(album("assets%2Fescape.jpg\n", "X\n") == nil)
    precondition(album("", "") == nil)
    do {
      let temp = folder.appendingPathComponent("tmp")
      try! FileManager.default.createDirectory(at: temp, withIntermediateDirectories: false)
      let downloaded = temp.appendingPathComponent("a81f.pdf")
      try! firstBytes.write(to: downloaded)
      let data = folder.appendingPathComponent("Library/Application Support/data")
      let mail = data.appendingPathComponent("mail")
      let sibling = data.appendingPathComponent("mailbox")
      for dir in [mail, sibling] {
        try! FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        try! firstBytes.write(to: dir.appendingPathComponent("a.pdf"))
      }
      let path = "app:/data/mail/a.pdf\n"
      let name = "Report.pdf\n"
      precondition(album(path, name) == nil)
      try! JSONEncoder().encode(["app:/data/mail"]).write(
        to: folder.appendingPathComponent("ExactDragReads.json"))
      precondition(album(path, name)?.files == true)
      try! FileManager.default.createSymbolicLink(
        at: mail.appendingPathComponent("alias"), withDestinationURL: sibling)
      for other in ["mailbox", "mail/../mailbox", "mail/alias"] {
        precondition(album("app:/data/\(other)/a.pdf\n", name) == nil)
      }
      let fileItems = album("app:/tmp/a81f.pdf\n", "Report.pdf\n")!.dragItems()
      try! FileManager.default.removeItem(at: downloaded)
      let local = HeldDrop()
      local.items = fileItems
      precondition(FileDrop.transfer(local) != nil)
      let provider = fileItems[0].itemProvider
      precondition(provider.suggestedName == "Report.pdf")
      var received: Data?
      provider.loadFileRepresentation(forTypeIdentifier: UTType.pdf.identifier) { url, _ in
        let data = url.flatMap { try? Data(contentsOf: $0) }
        DispatchQueue.main.async { received = data }
      }
      let deadline = Date(timeIntervalSinceNow: 5)
      while received == nil && Date() < deadline {
        RunLoop.main.run(mode: .default, before: deadline)
      }
      precondition(received == firstBytes)
    }
    let fileOffer = album(pair, titles)!
    precondition(fileOffer.files && fileOffer.photos.map(\.name) == ["山.jpg", "A%.png"])
    @MainActor func missing(_ title: String, _ body: String) -> LinkOffer? {
      let markup = body + "<p><img src='assets/missing.jpg'></p>"
      let count = UInt32((title + markup).utf8.count)
      sourceScene.bytes = Data((title + markup + "assets%2Fmissing.jpg\n").utf8) as NSData
      sourceScene.offer = ExactSceneDragOffer(
        plain_end: UInt32(title.utf8.count), html_end: count,
        type_end: count, data_end: count, assets_end: UInt32(sourceScene.bytes.length),
        has_pictures: 1)
      return LinkOffer(sourceScene, 9, resources: folder)
    }
    precondition(missing("", "") == nil)
    precondition(missing("Peak", "")?.plain == "Peak")
    precondition(missing("", "<p>Peak</p>") != nil)
    for title in ["", "Peak"] {
      let html = "<img src='assets/z.jpg'>"
      let size = UInt32((title + html).utf8.count)
      sourceScene.offer = ExactSceneDragOffer(
        plain_end: UInt32(title.utf8.count), html_end: size,
        type_end: size, data_end: size, assets_end: size + UInt32(picture.utf8.count),
        has_pictures: 1)
      sourceScene.bytes = Data((title + html + picture).utf8) as NSData
      precondition(LinkOffer(sourceScene, 9, resources: folder)?.document?.types.first == .flatRTFD)
      sourceScene.bytes = Data((title + html).utf8) as NSData
      sourceScene.offer?.assets_end = size
      let empty = LinkOffer(sourceScene, 9, resources: folder)
      if title.isEmpty {
        precondition(empty == nil)
      } else {
        precondition(empty?.plain == title && empty?.document?.types.isEmpty == true)
      }
      sourceScene.offer?.has_pictures = 0
      precondition(LinkOffer(sourceScene, 9, resources: folder)?.html == Data(html.utf8))
    }
    sourceScene.bytes = NSData()
    sourceScene.offer = nil
    func checkDocument(_ rich: Data?, _ html: Data?) {
      let readable = String(decoding: html!, as: UTF8.self)
      precondition(
        readable
          == markup.replacingOccurrences(
            of: "assets/z.jpg",
            with: "data:image/jpeg;base64," + firstBytes.base64EncodedString()))
      let text = try! NSAttributedString(
        data: rich!,
        options: [.documentType: NSAttributedString.DocumentType.rtfd], documentAttributes: nil)
      precondition(text.string.hasPrefix("山\n"))
      let attachment = text.attribute(.attachment, at: 2, effectiveRange: nil) as? NSTextAttachment
      precondition(attachment?.fileWrapper?.regularFileContents == firstBytes)
    }
    let card = cardOffer.dragItems()
    precondition(card.count == 1)
    let offered = card[0].itemProvider
    precondition((card[0].localObject as? LocalLinkTransfer)?.data == "42")
    precondition(!offered.hasItemConformingToTypeIdentifier(UTType.image.identifier))
    for type in [UTType.flatRTFD, .plainText, .html] {
      precondition(offered.hasItemConformingToTypeIdentifier(type.identifier))
    }
    let albumItems = fileOffer.dragItems()
    precondition(albumItems.map { $0.itemProvider.suggestedName } == ["山.jpg", "A%.png"])
    var documentData: Data?
    var embeddedHTML: Data?
    var fileData: Data?
    offered.loadDataRepresentation(forTypeIdentifier: UTType.flatRTFD.identifier) { data, _ in
      DispatchQueue.main.async { documentData = data }
    }
    offered.loadDataRepresentation(forTypeIdentifier: UTType.html.identifier) { data, _ in
      DispatchQueue.main.async { embeddedHTML = data }
    }
    albumItems[1].itemProvider.loadFileRepresentation(forTypeIdentifier: UTType.png.identifier) {
      url, _ in
      let data = url.flatMap { try? Data(contentsOf: $0) }
      DispatchQueue.main.async { fileData = data }
    }
    let end = Date(timeIntervalSinceNow: 4)
    while (documentData == nil || embeddedHTML == nil || fileData == nil) && Date() < end {
      RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.01))
    }
    checkDocument(documentData, embeddedHTML)
    precondition(fileData == secondBytes)
    scene.bytes = Data((pair + titles).utf8) as NSData
    scene.offer = ExactSceneDragOffer(
      plain_end: 0, html_end: 0, type_end: 0, data_end: 0,
      assets_end: UInt32(pair.utf8.count), lift_shape: 1, lift_inset: -12, lift_radius: 27)
    bindLift()
    let collection = control.interactions.compactMap { $0 as? UIDragInteraction }.first!
    let files = host.linkDragItems(collection, at: point, resources: folder)
    precondition(files.count == 2)
    let top = host.linkPreview(collection, files[0])!
    precondition(host.linkPreview(collection, files[1])?.parameters.visiblePath?.bounds == plate)
    scroll.contentOffset.y = 25
    let returning = host.dragInteraction(
      collection, previewForCancelling: files[1], withDefault: top)
    precondition(returning?.target.center.y == top.target.center.y - 25)
    scene.header.generation += 1
    precondition(files.allSatisfy { host.linkPreview(collection, $0) == nil })
    print("Spring link passed")
  }
}
