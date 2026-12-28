import UIKit

/// The scenes of a signed-in app over its one account origin (LLP 1172.009.001 §5). The app's
/// delegate keeps this value while a scene is connected or asked for.
@MainActor
final class AccountScenes: AccountWindows {
  private static let activity = "exact.window.open"
  private static let key = unsafeBitCast(AccountScenes.self, to: UnsafeRawPointer.self)
  /// Where the scenes that pages asked for open. The system may keep an activity, so it gets a
  /// name for the place only. A change of login forgets every place.
  private var asked: [String: String] = [:]

  static func shared() -> AccountScenes {
    let app = UIApplication.shared.delegate!
    if let scenes = objc_getAssociatedObject(app, key) as? AccountScenes { return scenes }
    let scenes = AccountScenes()
    objc_setAssociatedObject(app, key, scenes, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return scenes
  }

  /// Opens each window that `page` asked for, and closes its own if the app has another.
  static func open(askedBy page: SessionView) {
    let app = UIApplication.shared
    // A full-screen page takes this page out of its window.
    let scene = app.connectedScenes.first { ($0.delegate as? AccountScene)?.page === page }?.session
    // UIKit adds a new scene to openSessions after this turn.
    var opened = false
    while let session = page.session {
      var url: UnsafePointer<UInt8>?
      var target: UnsafePointer<UInt8>?
      var urlLength = 0
      var targetLength = 0
      var reuse = false
      var epoch: UInt64 = 0
      let kind = exact_account_view_take_window_intent(
        session, &url, &urlLength, &target, &targetLength, &reuse, &epoch)
      if kind == 0 { return }
      if kind == 1 {
        let place = String(
          decoding: UnsafeBufferPointer(start: url, count: urlLength), as: UTF8.self)
        if app.supportsMultipleScenes {
          opened = shared().request(place, reuse: reuse) != scene || opened
        } else {
          page.follow(place)
        }
      } else if let scene,
        opened || app.openSessions.count(where: { $0.role == .windowApplication }) > 1
      {
        app.requestSceneSessionDestruction(scene, options: nil, errorHandler: nil)
      }
    }
  }

  /// The scene that comes to the front, or nil for a new one.
  // https://developer.apple.com/documentation/uikit/uiapplication/requestscenesessionactivation(_:useractivity:options:errorhandler:)
  private func request(_ place: String, reuse: Bool) -> UISceneSession? {
    let shown = UIApplication.shared.connectedScenes.first {
      reuse && ($0.delegate as? AccountScene)?.page?.place == place
    }
    let activity = NSUserActivity(activityType: Self.activity)
    if shown == nil {
      let name = "\(Self.activity) \(UUID().uuidString)"
      asked[name] = place
      activity.userInfo = [Self.activity: name]
      activity.targetContentIdentifier = name
    }
    UIApplication.shared.requestSceneSessionActivation(
      shown?.session, userActivity: activity, options: nil, errorHandler: nil)
    return shown?.session
  }

  /// The name of the place that `scene`, which connects with `options`, was asked for.
  static func connect(_ scene: UIScene, _ options: UIScene.ConnectionOptions) -> String? {
    let conditions = UISceneActivationConditions()
    conditions.canActivateForTargetContentIdentifierPredicate = NSPredicate(
      format: "NOT (self BEGINSWITH %@)", activity)
    scene.activationConditions = conditions
    return options.userActivities.first?.userInfo?[activity] as? String
  }

  func place(_ name: String?) -> String {
    name.flatMap { asked.removeValue(forKey: $0) } ?? "/"
  }

  /// Whether the origin goes with `window`, whose page is gone: no other is open or asked for.
  func ends(with window: AccountScene) -> Bool {
    _ = place(window.asked)
    remove(window)
    return isEmpty && asked.isEmpty
  }

  static func end() {
    objc_setAssociatedObject(
      UIApplication.shared.delegate!, key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }

  override func left() {
    asked = [:]
    // The app switcher keeps a picture of each scene that a person does not see.
    // https://developer.apple.com/documentation/uikit/uiapplication/requestscenesessionrefresh(_:)
    DispatchQueue.main.async {
      let app = UIApplication.shared
      for session in app.openSessions
      where session.scene.map({ $0.activationState == .background }) ?? true {
        app.requestSceneSessionRefresh(session)
      }
    }
  }
}

/// One scene of the app, which shows its own mount of the shared origin.
@MainActor
final class AccountScene: AccountOriginStartup, AccountWindow {
  private let id = (UIApplication.shared.delegate as? AppDelegate)?.allocateSessionId() ?? 0
  /// The name of the place that it was asked for.
  fileprivate var asked: String?
  private var joined = false

  override var pageID: UInt64 { id }
  var page: SessionView? { mounted }

  /// The windows share the running release.
  override var deliveryOwner: NSObject { AccountScenes.shared() }

  override func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions
  ) {
    asked = AccountScenes.connect(scene, options)
    super.scene(scene, willConnectTo: session, options: options)
  }

  override func begin(_ area: CGRect) {
    guard !joined else { return }
    joined = true
    let scenes = AccountScenes.shared()
    scenes.add(id, self, at: scenes.place(asked))
    if scenes.host == nil { scenes.begin(origin(area, scenes.adapt)) }
  }

  func replace(
    at url: String, with raw: UnsafeMutableRawPointer?, pictures: ((AnyObject) -> Void)?
  ) {
    if let raw {
      // The origin has the size of the window that began it.
      let size = view.safeAreaLayoutGuide.layoutFrame.size
      _ = exact_session_resize(raw, Float(size.width), Float(size.height), bodyFont)
    }
    mount(raw, at: url, pictures: pictures)
  }

  func leave(opened: Bool) { mount(nil) }

  func refuse(_ why: String) { show(why) }

  override func end() {
    guard AccountScenes.shared().ends(with: self) else { return }
    super.end()
    AccountScenes.end()
  }
}

extension SessionView {
  fileprivate var place: String? {
    session.map { session in stringBytes { exact_session_url(session, $0) } }
  }

  /// Opens `place` here after this turn, in which the page may present another.
  fileprivate func follow(_ place: String) {
    DispatchQueue.main.async { [weak self] in
      guard let self, let session = self.session else { return }
      _ = Array(place.utf8).withUnsafeBufferPointer {
        exact_session_open(session, $0.baseAddress, $0.count)
      }
      self.take()
    }
  }
}
