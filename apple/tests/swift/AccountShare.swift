import Foundation

let shareGroup = URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent()
  .absoluteString
nonisolated(unsafe) var sharePrefix = "/share?text="
let shareNames = ["", "", "text"]
let origin = UnsafeMutableRawPointer(bitPattern: 1)!
/// What the origin says of its login, and what its next pump makes of it.
nonisolated(unsafe) var login: UInt32 = 1
nonisolated(unsafe) var next: UInt32?
nonisolated(unsafe) var received = 0
nonisolated(unsafe) var delivery: Task<Void, Never>?

func exact_account_origin_login(_: UnsafeMutableRawPointer) -> UInt32 { login }
func exact_session_url(
  _: UnsafeMutableRawPointer, _ count: UnsafeMutablePointer<Int>
) -> UnsafePointer<UInt8>? { nil }

@MainActor final class UIScene: NSObject {
  static let didActivateNotification = Notification.Name("active")
  enum State { case foregroundActive, background }
  let activationState = State.foregroundActive
}
@MainActor final class Window { let windowScene: UIScene? = UIScene() }
@MainActor class ScreenController: NSObject { var soleSession: SessionView? { nil } }
@MainActor final class SessionView {
  let window: Window? = Window()
  let failure: NSObject? = nil
  let session: UnsafeMutableRawPointer? = origin
  /// Where it opened, and where it is. A retired view answers nothing.
  let opened: String
  var url: String
  init(at url: String) { (opened, self.url) = (url, url) }
  func open(_ url: String) { self.url = url }
}
/// The one view that is asked where it is.
@MainActor var shown: SessionView?
@MainActor func stringBytes(
  _: (UnsafeMutablePointer<Int>) -> UnsafePointer<UInt8>?
) -> String { shown?.url ?? "" }

struct AccountOriginEntries { var pump: (UnsafeMutableRawPointer) -> Bool }
struct AccountOriginHost { let entries: AccountOriginEntries }
@MainActor class AccountOriginStartup: ScreenController {
  var mounted: SessionView?
  override var soleSession: SessionView? { mounted }
  func origin(
    _ area: CGRect, _ adapt: (inout AccountOriginEntries) -> Void = { _ in }
  ) -> AccountOriginHost {
    var entries = AccountOriginEntries { _ in
      guard let to = next else { return false }
      (login, next) = (to, nil)
      MainActor.assumeIsolated { shown?.url = "" }
      return true
    }
    adapt(&entries)
    return AccountOriginHost(entries: entries)
  }
  func mount(
    _ session: UnsafeMutableRawPointer?, at url: String = "exact3:///",
    pictures: ((AnyObject) -> Void)? = nil
  ) {
    mounted = session.map { _ in SessionView(at: url) }
    shown = mounted
  }
}
@MainActor func receive(_ screen: AccountOriginStartup, foreground: Bool) {
  received += 1
  delivery = receiveSharedText(screen, foreground: foreground)
}

/// The app with the account origin's order of calls: a login that changes takes the view away, and
/// a login shows its own once its records are read.
@MainActor final class App {
  let scene = AccountShare()
  lazy var host = scene.origin(CGRect())
  init() {
    login = 1
    scene.mount(origin)
  }
  var opened: String { scene.mounted!.opened }
  func go(_ url: String) { scene.mounted!.url = url }
  func pump() { _ = host.entries.pump(origin) }
  func foreground() { scene.sceneWillEnterForeground(UIScene()) }
  func change(
    to state: UInt32, thenTo later: UInt32? = nil, beforeMount meanwhile: () -> Void = {}
  ) {
    next = state
    pump()
    if state == 2 { scene.mount(nil) }
    meanwhile()
    next = later
    pump()
    scene.mount(origin)
  }
}

@main struct Check {
  @MainActor static func main() async throws {
    let (home, share) = ("exact3:///", "/share?text=a%2Bb")
    func expect(_ app: App, _ url: String, _ number: Int32) {
      if app.opened != url { exit(number) }
    }
    var app = App()
    app.go(share)
    app.pump()
    app.change(to: 2)
    expect(app, share, 1)

    // The share was handed over. Another person who signs in starts at home.
    app.go("/")
    app.change(to: 2)
    expect(app, home, 2)
    app.change(to: 1)
    expect(app, home, 2)

    // The sheet is cancelled, and a later sign-in starts from another page.
    app = App()
    app.go(share)
    app.pump()
    app.go("/scores?text=week")
    app.change(to: 2)
    expect(app, home, 3)

    // A share that one person opened stays behind when they sign out, and when another person
    // signs in over them.
    app.go(share)
    app.pump()
    app.change(to: 1)
    expect(app, home, 4)
    app.change(to: 2)
    app.go(share)
    app.change(to: 2)
    expect(app, home, 4)

    // The login ends before its view is there.
    app = App()
    app.go(share)
    app.change(to: 2, thenTo: 1)
    expect(app, home, 5)

    let before = received
    app.scene.mount(nil)
    if received != before { exit(6) }
    app.scene.sceneWillEnterForeground(UIScene())
    if received != before + 1 { exit(6) }

    // A second share arrives between the login and its view. It waits for the next foreground entry.
    let inbox = try ShareInbox.shared(shareGroup)
    try inbox.save("a+b")
    app = App()
    app.foreground()
    await delivery?.value
    if app.scene.mounted!.url != share { exit(7) }
    try inbox.save("second")
    app.change(to: 2) { app.foreground() }
    await delivery?.value
    if app.scene.mounted!.url != share { exit(7) }
    app.foreground()
    await delivery?.value
    if app.scene.mounted!.url != "/share?text=second" { exit(7) }

    // The route of shares without a share is a page like any other.
    for (prefix, page, code) in [
      ("/share?text=", "/share", 8), ("/?text=", "/", 8),
      ("/share?text=", "/share?text=", 9), ("/share?text=", "/share?sort=recent", 10),
    ] {
      sharePrefix = prefix
      app = App()
      app.go(page)
      app.change(to: 2)
      expect(app, home, Int32(code))
    }
  }
}
