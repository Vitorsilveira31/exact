import UIKit

/// The scene of an app whose plan declares an account partition (LLP 1172.026.006 §8, LLP
/// 1172.009 E15). It begins the account origin once its view has a size and the app is
/// active, and shows each engine the origin mounts in a session view of its own: at every
/// change of login the old view is disposed before the new one is shown, so nothing typed
/// under one account carries to the next, and every pump of the same mount presents what its
/// engine has new. With `delivery.json` the origin reads the active release's envelope once it
/// begins, after any prewarm, and the scene keeps the delivery host, lending it to each mounted
/// view: a change of login hands it back before the old view goes, so its health mark is never
/// cancelled, and it closes with the scene. The origin and its observers hang off this
/// controller and go with its scene (P12). `AccountScene` is the scene of an app with several.
///
/// `ScreenController` places the view like the view of any other app.
@MainActor
class AccountOriginStartup: ScreenController, UIWindowSceneDelegate {
  var window: UIWindow?
  var pageID: UInt64 { 1 }
  var mounted: SessionView? { sessions.first }
  private var host: AccountOriginHost?
  private var refusal: UILabel?

  override func openSessions(in area: CGRect) { begin(area) }

  var bodyFont: Float {
    Float(UIFont.preferredFont(forTextStyle: .body, compatibleWith: traitCollection).pointSize)
  }

  /// What keeps the delivery host.
  var deliveryOwner: NSObject { self }

  func begin(_ area: CGRect) {
    guard host == nil else { return }
    let host = origin(area)
    host.onMount = { [weak self] session in
      guard let self else {
        // The controller went before the view it was handed: free it here.
        if let session { exact_session_free(session) }
        return
      }
      self.mount(session, pictures: self.host?.entries.showPictures)
    }
    host.onUpdate = { [weak self] in self?.mounted?.take() }
    host.onRefusal = { [weak self] why in self?.show(why) }
    host.onAuthorize = { [weak self] url, callback, done in
      guard let view = self?.mounted else { return done(2, nil) }
      accountOriginAuthorize(view, url, callback, done)
    }
    self.host = host
    host.begin()
  }

  /// The app's origin, which has not begun, with its entries as `adapt` leaves them.
  func origin(
    _ area: CGRect, _ adapt: (inout AccountOriginEntries) -> Void = { _ in }
  ) -> AccountOriginHost {
    // https://developer.apple.com/documentation/foundation/filemanager/url(for:in:appropriatefor:create:)
    let support =
      (try? FileManager.default.url(
        for: .applicationSupportDirectory, in: .userDomainMask, appropriateFor: nil,
        create: false))?.path ?? ""
    var entries = AccountOriginEntries.linked(
      record: accountOriginRecord(), support: support, appId: Bundle.main.bundleIdentifier ?? "",
      viewport: (Float(area.width), Float(area.height), bodyFont), measure: measureText)
    adapt(&entries)
    // The delivery manifests are read only as the origin begins, once the app is active.
    let plan = { [weak owner = deliveryOwner] () -> String in
      let delivered = owner.flatMap { originDeliveryPlan($0) }
      return delivered ?? Bundle.main.path(forResource: "origin", ofType: "plan") ?? ""
    }
    // https://developer.apple.com/documentation/uikit/uiapplication/protecteddatadidbecomeavailablenotification
    // https://developer.apple.com/documentation/uikit/uiapplication/applicationstate
    return AccountOriginHost(
      entries: entries, planPath: plan,
      isActive: { UIApplication.shared.applicationState == .active },
      protectedData: UIApplication.protectedDataDidBecomeAvailableNotification,
      becameActive: UIApplication.didBecomeActiveNotification)
  }

  func mount(
    _ session: UnsafeMutableRawPointer?, at url: String = "exact3:///",
    pictures: ((AnyObject) -> Void)? = nil
  ) {
    remount { session.flatMap { self.shown($0, pictures: pictures) } }
    mounted?.open(openingShortcut(self, url), launching: true)
  }

  /// Shows another view, or none, after the mounted one, which hands the delivery host back first.
  private func remount(_ make: () -> SessionView?) {
    let next = AccountOriginRemount.swap(
      mounted, keep: { keepOriginDelivery(self.deliveryOwner, from: $0) },
      dispose: {
        $0.dispose()
        $0.removeFromSuperview()
      }, make: make, lend: { lendOriginDelivery(self.deliveryOwner, to: $0) })
    sessions = next.map { [$0] } ?? []
  }

  private func shown(
    _ session: UnsafeMutableRawPointer, pictures: ((AnyObject) -> Void)?
  ) -> SessionView? {
    #if DEVELOPMENT
      do {
        try SessionView.installDevelopmentSites(session)
      } catch {
        exact_session_free(session)
        show(String(describing: error))
        return nil
      }
    #endif
    let area = view.safeAreaLayoutGuide.layoutFrame
    let shown = SessionView(frame: area, identity: 1, openAtCreation: false)
    shown.session = session
    pictures?(shown)
    attachRangeReader(shown, session)
    shown.font = bodyFont
    view.addSubview(shown)
    followPage(self, shown)
    return shown
  }

  func show(_ message: String) {
    let label = UILabel()
    label.text = message
    label.font = .preferredFont(forTextStyle: .body)
    label.textAlignment = .center
    label.numberOfLines = 0
    label.translatesAutoresizingMaskIntoConstraints = false
    view.addSubview(label)
    let margins = view.layoutMarginsGuide
    NSLayoutConstraint.activate([
      label.leadingAnchor.constraint(equalTo: margins.leadingAnchor),
      label.trailingAnchor.constraint(equalTo: margins.trailingAnchor),
      label.centerYAnchor.constraint(equalTo: view.safeAreaLayoutGuide.centerYAnchor),
    ])
    refusal = label
  }

  // https://developer.apple.com/documentation/uikit/uiscenedelegate/scene(_:willconnectto:options:)
  func scene(
    _ scene: UIScene, willConnectTo session: UISceneSession, options: UIScene.ConnectionOptions
  ) {
    guard let scene = scene as? UIWindowScene else { return }
    connectShortcut(self, options)
    let window = UIWindow(windowScene: scene)
    window.rootViewController = self
    self.window = window
    window.makeKeyAndVisible()
  }

  // https://developer.apple.com/documentation/uikit/uiscenedelegate/scenediddisconnect(_:)
  func sceneDidDisconnect(_ scene: UIScene) {
    // The view goes before the origin it was made from.
    remount { nil }
    end()
    window = nil
  }

  /// The scene is gone, and its view. The origin and the delivery host go with it.
  func end() {
    host = nil
    closeOriginDelivery(deliveryOwner)
  }
}

@MainActor private func followPage(_: some UIViewController, _: some UIView) {}

// Without delivery these private generic fallbacks compile to nothing; an app with
// `delivery.json` carries the account scene's own in `Links.swift`, which outrank them.
@inline(__always)
private func originDeliveryPlan<T: NSObject>(_: T) -> String? { nil }
@inline(__always)
private func lendOriginDelivery<T: NSObject>(_: T, to _: SessionView) {}
@inline(__always)
private func keepOriginDelivery<T: NSObject>(_: T, from _: SessionView) {}
@inline(__always)
private func closeOriginDelivery<T: NSObject>(_: T) {}

@MainActor private func connectShortcut(_: some UIViewController, _: UIScene.ConnectionOptions) {}
@MainActor private func openingShortcut(_: some UIViewController, _ fallback: String) -> String {
  fallback
}
