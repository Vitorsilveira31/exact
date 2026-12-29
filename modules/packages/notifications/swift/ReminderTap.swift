import ExactNotifications
import UIKit
import UserNotifications

private func reminderClick(_: some NSObject) -> (@MainActor @Sendable (NSObject, Bool) -> Void)? {
  nil
}

// PushPresentation.swift supplies the concrete overload.
private func pushTapPath(_: some NSObject) -> String? { nil }

// PushAnswer.swift supplies the concrete overloads.
private func declarePushAnswers(_: some NSObject) {}
private func answerPush(_: some NSObject, _: @escaping @Sendable () -> Void) -> Bool { false }

@MainActor func notificationScene() -> UIWindowScene? {
  let windows = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }
  return windows.first { $0.activationState == .foregroundActive && $0.keyWindow != nil }
    ?? windows.first { $0.keyWindow != nil } ?? windows.first
}

/// A scene connection and a delegate callback can describe the same delivery.
/// A repeating request keeps its identifier but has a new delivery date.
final class ReminderTap: Sendable {
  private let path: String
  private let delivery: String

  init?(_ response: UNNotificationResponse?) {
    guard let response,
      let path = response.exactReminderPath ?? pushTapPath(response)
    else { return nil }
    let notification = response.notification
    self.path = path
    delivery =
      "\(notification.date.timeIntervalSinceReferenceDate):\(notification.request.identifier)"
  }

  @MainActor func take(in scene: UIScene) -> String? {
    var info = scene.session.userInfo ?? [:]
    guard info["exact.reminderDelivery"] as? String != delivery else { return nil }
    info["exact.reminderDelivery"] = delivery
    scene.session.userInfo = info
    return path
  }
}

/// UNUserNotificationCenter requires its delegate before the app finishes launching.
@MainActor func receiveReminderTaps(_ app: AppDelegate) {
  UNUserNotificationCenter.current().delegate = app
  declarePushAnswers(app)
}

@MainActor func reminderLocation(_ scene: UIWindowScene, _ options: UIScene.ConnectionOptions)
  -> String?
{
  let app = UIApplication.shared.delegate as? AppDelegate
  if let app, let response = options.notificationResponse, let click = reminderClick(response) {
    click(app, true)
    return nil
  }
  let tap = ReminderTap(options.notificationResponse) ?? app?.waitingReminder
  app?.waitingReminder = nil
  return tap?.take(in: scene)
}

extension AppDelegate: UNUserNotificationCenterDelegate {
  /// A tap that came before any window. The first window takes it.
  fileprivate var waitingReminder: ReminderTap? {
    get { objc_getAssociatedObject(self, waitingReminderKey) as? ReminderTap }
    set {
      objc_setAssociatedObject(
        self, waitingReminderKey, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    }
  }
  private var waitingReminderKey: UnsafeRawPointer {
    unsafeBitCast(ReminderTap.self, to: UnsafeRawPointer.self)
  }

  nonisolated func userNotificationCenter(
    _ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse,
    withCompletionHandler completion: @escaping @Sendable () -> Void
  ) {
    if answerPush(response, completion) { return }
    let tap = ReminderTap(response)
    let target = response.targetScene
    let click = reminderClick(response)
    Task { @MainActor in
      defer { completion() }
      if let click {
        click(self, false)
        return
      }
      guard let tap else { return }
      guard
        let scene = target ?? notificationScene(),
        let delegate = scene.delegate as? SceneDelegate,
        let screen = delegate.window?.rootViewController as? ScreenController
      else {
        waitingReminder = tap
        return
      }
      guard let location = tap.take(in: scene) else { return }
      screen.sessions.forEach { $0.syncWindowAuthFence() }
      if screen.sessions.isEmpty {
        screen.restorationActivity = nil
        screen.location = location
      } else {
        screen.open(location)
      }
    }
  }
}
