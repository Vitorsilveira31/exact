import UIKit
import UserNotifications

/// A push whose `category` has a row in `notification_actions` of app.json.
struct PushAnswer: Decodable {
  struct Header: Decodable { let name, value: String }
  struct Button: Decodable { let id, title: String }
  struct Reply: Decodable {
    var title: String?
    let body: String
  }

  let url: String
  let headers: [Header]?
  let buttons: [Button]
  let unconfirmed: String

  /// The rows that the build checked, by category.
  static func rows() -> [String: Self] {
    try! JSONDecoder().decode([String: Self].self, from: Data(exactPushAnswers.utf8))
  }

  /// What the person reads after a press, or nil when the server has nothing to say. A lost reply
  /// does not mean that the server refused, so any other outcome is `unconfirmed`.
  func reply(to action: String, _ answer: String?) async -> Reply? {
    let unknown = Reply(body: unconfirmed)
    guard let answer,
      let body = try? JSONEncoder().encode(["action": action, "answer": answer])
    else { return unknown }
    var head = [url, "content-type", "application/json"]
    for header in headers ?? [] { head += [header.name, header.value] }
    let request = Data((head.joined(separator: "\n") + "\n\n").utf8) + body
    guard
      let (status, text) = await exactPushSender.send(request, milliseconds: 8000, limit: 64 << 10)
    else { return unknown }
    if status == 204 { return nil }
    guard 200..<300 ~= status || 400..<500 ~= status,
      let reply = try? JSONDecoder().decode(Reply.self, from: text), !reply.body.isEmpty
    else { return unknown }
    return reply
  }
}

/// iOS needs the categories before the app finishes launching.
@MainActor func declarePushAnswers(_: AppDelegate) {
  let categories = PushAnswer.rows().map { name, row in
    let actions = row.buttons.map {
      UNNotificationAction(identifier: $0.id, title: $0.title, options: .authenticationRequired)
    }
    return UNNotificationCategory(identifier: name, actions: actions, intentIdentifiers: [])
  }
  UNUserNotificationCenter.current().setNotificationCategories(Set(categories))
}

/// Whether the host posted this notification after a press.
func answerNotice(_ notification: UNNotification) -> Bool {
  notification.request.content.userInfo["exact.answered"] != nil
}

/// Takes the press of a declared button, and calls `done` once the person can read the outcome.
func answerPush(_ response: UNNotificationResponse, _ done: @escaping @Sendable () -> Void) -> Bool
{
  let request = response.notification.request
  let action = response.actionIdentifier
  guard request.trigger is UNPushNotificationTrigger,
    let row = PushAnswer.rows()[request.content.categoryIdentifier],
    row.buttons.contains(where: { $0.id == action })
  else { return false }
  let (id, title) = (request.identifier, request.content.title)
  let answer = request.content.userInfo["answer"] as? String
  let path = pushPath(response.notification) ?? ""
  Task { @MainActor in
    let task = UIApplication.shared.beginBackgroundTask()
    if let reply = await row.reply(to: action, answer) {
      let notice = UNMutableNotificationContent()
      notice.title = reply.title ?? title
      notice.body = reply.body
      notice.userInfo = ["exact.answered": true, "navigate": path]
      // The server's push with the same collapse id replaces the notice.
      let request = UNNotificationRequest(identifier: id, content: notice, trigger: nil)
      try? await UNUserNotificationCenter.current().add(request)
    }
    done()
    UIApplication.shared.endBackgroundTask(task)
  }
  return true
}
