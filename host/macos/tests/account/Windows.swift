import AppKit

// Drive the windows of one account over a double of its origin: which window opens where, what
// each shows after a pump, and that every page is gone before the origin may answer.

/// The origin: what the host told it, and what it shows next.
@MainActor
enum Origin {
  static var open: [UInt64: String] = [:]
  static var closed: [UInt64] = []
  static var mounts: [UInt64: UInt64] = [:]
  static var leaving = false
  static var signingIn: UInt64 = 0
  static var asked: [(url: StaticString, target: StaticString)] = []
  static var finished = 0
  static var gone: () -> Void = {}
}

typealias Raw = UnsafeMutableRawPointer
typealias Bytes = UnsafePointer<UInt8>

@MainActor func exact_account_origin_open_window(_: Raw, _ id: UInt64, _ url: Bytes?, _ n: Int) {
  precondition(Origin.open[id] == nil, "window \(id) opened twice")
  Origin.open[id] = String(decoding: UnsafeBufferPointer(start: url, count: n), as: UTF8.self)
}
@MainActor func exact_account_origin_close_window(_: Raw, _ id: UInt64) {
  Origin.open[id] = nil
  Origin.closed.append(id)
}
@MainActor func exact_account_origin_window_mount(_: Raw, _ id: UInt64) -> UInt64 {
  Origin.mounts[id] ?? 0
}
@MainActor func exact_account_origin_window_view(_: Raw, _ id: UInt64) -> Raw? {
  Raw(bitPattern: UInt(Origin.mounts[id]!))
}
@MainActor func exact_account_origin_leaving(_: Raw) -> Bool { Origin.leaving }
@MainActor func exact_account_origin_views_gone(_: Raw) {
  Origin.leaving = false
  Origin.gone()
}
@MainActor func exact_account_origin_signing_in(_: Raw) -> UInt64 { Origin.signingIn }
@MainActor func exact_account_origin_finish(_: Raw, _: UInt64) { Origin.finished += 1 }
@MainActor func exact_account_view_take_window_intent(
  _: Raw, _ url: inout Bytes?, _ urlLength: inout Int, _ target: inout Bytes?,
  _ targetLength: inout Int, _: inout Bool, _: inout UInt64
) -> UInt32 {
  guard !Origin.asked.isEmpty else { return 0 }
  let next = Origin.asked.removeFirst()
  (url, urlLength) = (next.url.utf8Start, next.url.utf8CodeUnitCount)
  (target, targetLength) = (next.target.utf8Start, next.target.utf8CodeUnitCount)
  return 1
}

let macAppName = "Notes"
let frame = NSRect(x: 0, y: 0, width: 400, height: 640)

@MainActor
final class MacWindowRegistry {
  var windows: [UInt64: ExactWindow] = [:]
  var epochs: [UInt64] = []
  var forgotten = false
  /// Whether opening a window takes out the page that asked.
  var takesOut = false

  func open(_ id: UInt64, _ url: String) -> ExactWindow {
    let window = ExactWindow(
      contentRect: frame, styleMask: .titled, backing: .buffered, defer: true)
    window.isReleasedWhenClosed = false
    window.title = "alpha"
    let page = SessionView(
      planData: Data(), startURL: url, frame: frame, sessionId: id, isPrimary: id == 1)
    window.contentView = page
    window.sessionView = page
    windows[id] = window
    MacAccountWindows.begin(in: page)
    return window
  }

  func openWindow(
    askedBy host: SessionView, url: String, target: String, reuse: Bool, epoch: UInt64
  ) {
    epochs.append(epoch)
    _ = open(UInt64(windows.count + 1), url)
    if takesOut { host.teardownForTermination() }
  }

  func forgetRequests() { forgotten = true }

  func page(_ id: UInt64) -> SessionView { windows[id]!.sessionView! }
}

@main @MainActor
final class ExactMacAppDelegate: NSObject, NSApplicationDelegate {
  var windowRegistryStorage: AnyObject?
  private var primary: SessionView?
  func replacePrimarySession(_ view: SessionView) {
    precondition(view.isPrimaryWindow)
    primary = view
  }

  static func main() {
    let app = NSApplication.shared
    let delegate = ExactMacAppDelegate()
    app.delegate = delegate
    let registry = MacWindowRegistry()
    delegate.windowRegistryStorage = registry
    let first = registry.open(1, "/")
    guard let shared = registry.page(1).originStartupStorage as? MacAccountWindows,
      let host = shared.host
    else { fatalError("no account windows") }
    func pump(_ mounts: [UInt64: UInt64]) {
      Origin.mounts = mounts
      _ = host.entries.pump(Raw(bitPattern: 9)!)
    }
    func ask(_ url: StaticString) {
      Origin.asked.append((url, ""))
      MacAccountWindows.open(askedBy: registry.page(1))
    }

    // Two windows share the origin that the first began. Each shows its own mount.
    precondition(Origin.open == [1: "/"])
    pump([1: 1])
    ask("/notes/a")
    precondition(Origin.open == [1: "/", 2: "/notes/a"] && registry.epochs == [0])
    precondition(registry.page(2).originStartupStorage === shared && registry.page(2).mount == 0)
    pump([1: 1, 2: 2])
    let old = [registry.page(1), registry.page(2)]
    precondition(old.map(\.mount) == [1, 2] && old[1].startURL == "/notes/a")
    precondition(old.map(\.updates) == [1, 0] && delegate.primary === old[0])

    // The login changes while a third window still waits for its first rows.
    ask("/notes/b")
    registry.windows[2]!.presented = [NSPanel()]
    var left: Bool?
    Origin.gone = {
      left =
        left ?? old.allSatisfy(\.retired) && registry.windows[1]!.title == "Notes"
        && registry.windows[2]!.title == "Notes" && registry.page(2).mount == 0
        && registry.windows[2]!.sheets.isEmpty && registry.forgotten
    }
    Origin.leaving = true
    pump([:])
    guard left == true else { exit(2) }
    precondition(Origin.closed == [3], "the window that waited: \(Origin.closed)")
    pump([1: 3, 2: 4])
    precondition(registry.page(1).mount == 3 && registry.page(2).mount == 4)
    guard registry.page(2).startURL == "/" else { exit(3) }
    ask("/notes/c")
    precondition(registry.epochs.last == 1)

    // The sheet opens over the window that signs in.
    Origin.signingIn = 2
    var ended: [Int32] = []
    let authorize = {
      host.onAuthorize("https://example.org", "app:/oauth") { status, _ in ended.append(status) }
    }
    authorize()
    precondition(ended == [0] && registry.page(2).asked && !registry.page(1).asked)
    registry.windows[2]!.close()
    precondition(Origin.closed == [3, 2] && !registry.page(1).retired)
    authorize()
    precondition(ended == [0, 1])

    // A page that opening a window took out is not asked again.
    pump([1: 3, 4: 5])
    Origin.asked = [("/notes/d", ""), ("/notes/e", "")]
    registry.takesOut = true
    MacAccountWindows.open(askedBy: registry.page(4))
    guard Origin.asked.count == 1 else { exit(5) }

    // The app ends with its last window, or before it, and waits for its edits both times.
    NotificationCenter.default.post(name: NSApplication.willTerminateNotification, object: app)
    precondition(Origin.finished == 1 && first.sessionView === registry.page(1))
    first.close()
    precondition(Origin.finished == 1)
    for id: UInt64 in [4, 5] { registry.windows[id]!.close() }
    guard Origin.finished == 2 else { exit(4) }
  }
}
