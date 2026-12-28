import UIKit

@inline(__always) func supportsWindowRestoration(_: ScreenController) -> Bool { true }

/// The `start_url` of app.json, unless it is the root (LLP 1212.003 D2).
func freshWindowLocation(_: ScreenController) -> String {
  Bundle.main.object(forInfoDictionaryKey: "ExactStartLocation") as? String ?? "exact3:///"
}

/// Instance-owned Apple multi-window host (`LLP 1212.000` D1, D3, D4, `LLP 1212.003` D2; `P12`).
@MainActor
final class WindowHost {
  static let newTargetPrefix = "exact:new:"
  var webpageOrigin: URL? =
    (Bundle.main.object(forInfoDictionaryKey: "ExactWebpageOrigin") as? String)
    .flatMap(URL.init(string:))
  var committedWebpageURL: String?
  var committedTargetId: String?
  private var committedScene: ObjectIdentifier?
  private var originSynced = false

  private func decodeUTF8(_ ptr: UnsafePointer<UInt8>?, _ len: Int) -> String? {
    guard let ptr, len > 0 else { return nil }
    return String(decoding: UnsafeBufferPointer(start: ptr, count: len), as: UTF8.self)
  }

  private func httpURL(for canonical: String) -> URL? {
    guard let url = URL(string: canonical, relativeTo: webpageOrigin)?.absoluteURL,
      let scheme = url.scheme?.lowercased(), scheme == "http" || scheme == "https"
    else { return nil }
    return url
  }

  func publishActivity(_ view: SessionView) {
    guard let session = view.session else { return }
    if !originSynced {
      originSynced = true
      if var origin = webpageOrigin?.absoluteString {
        origin.withUTF8 { exact_session_set_webpage_origin(session, $0.baseAddress, $0.count) }
      }
    }
    let canonical = stringBytes { exact_session_url(session, $0) }
    let targetId = stringBytes { exact_session_target_id(session, $0) }
    let target = targetId.isEmpty ? nil : targetId
    let scene = view.window?.windowScene
    let sceneId = scene.map(ObjectIdentifier.init)
    guard !canonical.isEmpty,
      canonical != committedWebpageURL || target != committedTargetId || sceneId != committedScene
    else { return }
    committedWebpageURL = canonical
    committedTargetId = target
    committedScene = sceneId
    if let scene {
      let conditions = UISceneActivationConditions()
      conditions.canActivateForTargetContentIdentifierPredicate = NSPredicate(
        format: "NOT (self BEGINSWITH %@)", Self.newTargetPrefix)
      if let target {
        conditions.prefersToActivateForTargetContentIdentifierPredicate = NSPredicate(
          format: "self == %@", target)
      }
      scene.activationConditions = conditions
    }
    guard let url = httpURL(for: canonical) else { return }
    let activity = NSUserActivity(activityType: NSUserActivityTypeBrowsingWeb)
    activity.webpageURL = url
    if let target { activity.targetContentIdentifier = target }
    (view.hostViewController() ?? view).userActivity = activity
  }

  func drainIntents(_ view: SessionView) {
    guard let session = view.session else { return }
    let scene = view.window?.windowScene?.session
    // UIKit adds a new scene to openSessions after this turn.
    var opened = false
    while true {
      var uPtr: UnsafePointer<UInt8>?
      var tPtr: UnsafePointer<UInt8>?
      var uLen = 0
      var tLen = 0
      var flag = false
      var epoch: UInt64 = 0
      let kind = exact_session_take_window_intent(
        session, &uPtr, &uLen, &tPtr, &tLen, &flag, &epoch)
      if kind == 0 { break }
      if kind == 1, let url = decodeUTF8(uPtr, uLen) {
        if UIApplication.shared.supportsMultipleScenes {
          let webURL = httpURL(for: url)
          let activity = NSUserActivity(
            activityType: webURL == nil ? "exact.window.open" : NSUserActivityTypeBrowsingWeb)
          let info: [AnyHashable: Any] = [
            "exactUrl": url, "reuse": flag, "rooted": true, "epoch": epoch,
          ]
          activity.userInfo = info
          activity.requiredUserInfoKeys = Set(info.keys.compactMap { $0 as? String })
          activity.webpageURL = webURL
          var existingSession: UISceneSession?
          if flag, let target = decodeUTF8(tPtr, tLen) {
            activity.targetContentIdentifier = target
            existingSession =
              UIApplication.shared.connectedScenes
              .compactMap { $0 as? UIWindowScene }
              .first { scene in
                (scene.windows.first?.rootViewController as? ScreenController)?.sessions.contains {
                  ($0.windowHost as? WindowHost)?.committedTargetId == target
                } == true
              }?.session
          } else if !flag {
            activity.targetContentIdentifier = "\(Self.newTargetPrefix)\(UUID().uuidString)"
          }
          opened = opened || existingSession != scene
          UIApplication.shared.requestSceneSessionActivation(
            existingSession, userActivity: activity, options: nil, errorHandler: nil)
        } else {
          DispatchQueue.main.async { [weak view] in
            guard let view, let live = view.session else { return }
            var copy = url
            copy.withUTF8 { _ = exact_session_open(live, $0.baseAddress, $0.count) }
            view.take()
          }
        }
      } else if kind == 2, UIApplication.shared.supportsMultipleScenes, let scene,
        // A sign-out sets the flag. An action leaves the only window, as on an iPhone.
        flag || opened
          || UIApplication.shared.openSessions.count(where: { $0.role == .windowApplication }) > 1
      {
        UIApplication.shared.requestSceneSessionDestruction(
          scene, options: nil, errorHandler: nil)
      }
    }
  }

  func syncAuthFence(_ view: SessionView) {
    guard let session = view.session, exact_session_sync_auth_fence(session) else { return }
    drainIntents(view)
    view.take()
  }

  func exportRestorationActivity(_ view: SessionView) -> NSUserActivity? {
    guard let session = view.session else { return nil }
    var len = 0
    guard let ptr = exact_session_export_nav(session, &len), len > 0 else { return nil }
    let activity = NSUserActivity(activityType: "exact.window.restore")
    let rooted = (view.window?.rootViewController as? ScreenController)?.rootedLaunch == true
    activity.userInfo = ["nav": Data(bytes: ptr, count: len), "rooted": rooted]
    activity.requiredUserInfoKeys = ["nav", "rooted"]
    if let target = committedTargetId { activity.targetContentIdentifier = target }
    return activity
  }

  func restoreActivity(_ view: SessionView, _ activity: NSUserActivity) -> Bool {
    guard let session = view.session,
      let data = activity.userInfo?["nav"] as? Data, !data.isEmpty
    else { return false }
    let ok = data.withUnsafeBytes {
      exact_session_restore_nav(session, $0.bindMemory(to: UInt8.self).baseAddress, $0.count)
    }
    if ok { view.take() } else { NSLog("Exact refused saved navigation. %@", view.sessionError()) }
    return ok
  }
}
