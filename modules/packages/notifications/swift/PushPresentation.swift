import ExactNotifications
import UIKit
import UserNotifications

func pushTapPath(_ response: UNNotificationResponse) -> String? {
  guard response.actionIdentifier == UNNotificationDefaultActionIdentifier else { return nil }
  return pushPath(response.notification)
}

// PushAnswer.swift supplies the concrete overload.
private func answerNotice(_: some NSObject) -> Bool { false }

func pushPath(_ notification: UNNotification) -> String? {
  let request = notification.request
  guard exactPushRoutes,
    request.trigger is UNPushNotificationTrigger || answerNotice(notification)
  else { return nil }
  let info = request.content.userInfo
  let body = info["body"] as? [String: Any]
  guard let path = (info["navigate"] ?? body?["navigate"]) as? String else { return nil }
  return try? exactValidateReminderPath(path)
}

// Match decoded segments and form fields. The router keeps a trailing slash
// and reads repeated fields in order.
private struct PushLocation: Equatable {
  var path: [Data] = []
  var query: [Data: [Data]] = [:]

  init?(_ value: String) {
    let parts = value.prefix { $0 != "#" }.split(separator: "?", maxSplits: 1)
    guard let raw = parts.first else { return nil }
    for segment in raw.split(separator: "/", omittingEmptySubsequences: false) {
      guard let decoded = segment.removingPercentEncoding else { return nil }
      path.append(Data(decoded.utf8))
    }
    guard parts.count == 2 else { return }
    func field(_ raw: Substring) -> Data? {
      raw.replacingOccurrences(of: "+", with: " ").removingPercentEncoding.map { Data($0.utf8) }
    }
    for pair in parts[1].split(separator: "&") {
      let fields = pair.split(separator: "=", maxSplits: 1, omittingEmptySubsequences: false)
      guard let key = field(fields[0]), let value = field(fields.count == 2 ? fields[1] : "") else {
        return nil
      }
      query[key, default: []].append(value)
    }
  }
}

@MainActor func quietPush(_ path: String) -> Bool {
  guard UIApplication.shared.applicationState == .active,
    let scene = notificationScene(), scene.activationState == .foregroundActive,
    let window = (scene.delegate as? SceneDelegate)?.window, window === scene.keyWindow,
    let screen = window.rootViewController as? ScreenController,
    screen.sessions.count == 1,
    let view = screen.sessions.first, view.window === window, !view.isHidden, view.alpha > 0,
    let session = view.session
  else { return false }
  let entries = view.snapshot?.entries
  let entry = entries?.last(where: { $0.presented_stack != 0 }) ?? entries?.last
  if let fallback = exactPushNotFound {
    guard let entry, !(entry.route == fallback || entry.route == 0) else { return false }
  }
  var presented = screen.presentedViewController
  while let controller = presented {
    guard let group = view.modals.group(of: controller), !controller.isBeingDismissed else {
      return false
    }
    presented = controller.presentedViewController
    if presented == nil && entry?.modal_group != group { return false }
  }
  let current = stringBytes { exact_session_url(session, $0) }
  guard let target = PushLocation(path) else { return false }
  return target == PushLocation(current)
}

extension AppDelegate {
  nonisolated func userNotificationCenter(
    _ center: UNUserNotificationCenter, willPresent notification: UNNotification,
    withCompletionHandler completion:
      @escaping @Sendable (UNNotificationPresentationOptions) -> Void
  ) {
    let answered = answerNotice(notification)
    guard answered || notification.request.trigger is UNPushNotificationTrigger else {
      completion([])
      return
    }
    let show: UNNotificationPresentationOptions = [.banner, .list, .sound, .badge]
    guard exactQuietPushWhenShown, let path = pushPath(notification), !answered else {
      completion(show)
      return
    }
    Task { @MainActor in
      completion(quietPush(path) ? [] : show)
    }
  }
}
