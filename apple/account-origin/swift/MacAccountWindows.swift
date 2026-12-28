import AppKit

extension ExactWindow: AccountWindow {
  var page: SessionView? { sessionView.flatMap { $0.retired ? nil : $0 } }

  func replace(
    at url: String, with raw: UnsafeMutableRawPointer?, pictures: ((AnyObject) -> Void)?
  ) {
    guard let page else {
      if let raw { exact_session_free(raw) }
      return
    }
    MacAccountStartup.replace(page, in: self, at: url, with: raw, pictures: pictures)
  }

  /// A window that has shown no page yet was asked for under the old login, so it closes.
  func leave(opened: Bool) {
    guard let page else { return }
    if !opened && !page.isPrimaryWindow { return close() }
    sheets.forEach(endSheet)
    replace(at: "/", with: nil, pictures: nil)
    title = macAppName
    undoManager?.removeAllActions()
    // A menu that is tracking has the page on its stack until the run loop leaves its mode.
    RunLoop.main.perform(inModes: [.default]) { withExtendedLifetime(page) {} }
  }

  func refuse(_ why: String) { page?.presentRefusal(why) }
}

/// The windows of a signed-in Mac app (LLP 1172.009.001 §5). The page of every window keeps this
/// value, so it lives as long as a window does. A window's id is its page's session.
@MainActor
final class MacAccountWindows: AccountWindows {
  /// How often the login changed. A place that is kept under one login does not open under another.
  private var logins: UInt64 = 0
  private weak var menu: NSMenu?

  static func begin(in view: SessionView) {
    if let windows = shared() { return windows.add(view) }
    let windows = MacAccountWindows()
    guard let host = MacAccountStartup.origin(under: view, windows.adapt) else { return }
    windows.add(view)
    windows.observe()
    windows.begin(host)
  }

  /// Opens each window that the page of `host` asked for.
  static func open(askedBy host: SessionView) {
    guard let windows = host.originStartupStorage as? MacAccountWindows, let registry = registry()
    else { return }
    // Opening a window can take this page out.
    while let session = host.session, !host.retired {
      var url: UnsafePointer<UInt8>?
      var target: UnsafePointer<UInt8>?
      var urlLength = 0
      var targetLength = 0
      var reuse = false
      var epoch: UInt64 = 0
      let kind = exact_account_view_take_window_intent(
        session, &url, &urlLength, &target, &targetLength, &reuse, &epoch)
      if kind == 0 { return }
      // A Mac app closes its window by a host command, which this app does not take.
      guard kind == 1 else { continue }
      let text = { String(decoding: UnsafeBufferPointer(start: $0, count: $1), as: UTF8.self) }
      registry.openWindow(
        askedBy: host, url: text(url, urlLength), target: text(target, targetLength), reuse: reuse,
        epoch: windows.logins)
    }
  }

  private static func registry() -> MacWindowRegistry? {
    (NSApp.delegate as? ExactMacAppDelegate)?.windowRegistryStorage as? MacWindowRegistry
  }

  private static func shared() -> MacAccountWindows? {
    for window in NSApp.windows {
      let storage = (window as? ExactWindow)?.sessionView?.originStartupStorage
      if let windows = storage as? MacAccountWindows { return windows }
    }
    return nil
  }

  private func add(_ view: SessionView) {
    guard let window = view.window as? ExactWindow else { return }
    view.originStartupStorage = self
    NotificationCenter.default.addObserver(
      self, selector: #selector(closed), name: NSWindow.willCloseNotification, object: window)
    add(view.sessionId, window, at: view.startURL)
  }

  @objc private func closed(_ note: Notification) {
    if let window = note.object as? ExactWindow { remove(window) }
  }

  override func left() {
    logins += 1
    menu?.cancelTrackingWithoutAnimation()
    Self.registry()?.forgetRequests()
  }

  private func observe() {
    let center = NotificationCenter.default
    let menus = NSMenu.didBeginTrackingNotification
    center.addObserver(self, selector: #selector(tracking), name: menus, object: nil)
    let quits = NSApplication.willTerminateNotification
    center.addObserver(self, selector: #selector(quits(_:)), name: quits, object: nil)
  }

  @objc private func tracking(_ note: Notification) { menu = note.object as? NSMenu }

  @objc private func quits(_: Notification) { finish() }
}
