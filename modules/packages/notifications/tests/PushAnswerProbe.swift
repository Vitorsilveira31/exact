// Runs what a press shows against stand-ins for the server, the notification center and UIKit.
import Foundation
import UserNotifications

let exactPushAnswers = """
  {"swap": {"url": "https://a.example/answers", "headers": [{"name": "x-app", "value": "rota"}],
    "buttons": [{"id": "accept", "title": "Accept"}], "unconfirmed": "Not confirmed"}}
  """

final class Server: @unchecked Sendable {
  var next: (status: UInt16, body: Data)?
  var sent: [String] = []
  func send(_ request: Data, milliseconds: UInt64, limit: Int) async -> (
    status: UInt16, body: Data
  )? {
    precondition(milliseconds == 8000)
    sent.append(String(decoding: request, as: UTF8.self))
    return next
  }
}
let exactPushSender = Server()

@MainActor final class AppDelegate {}
@MainActor final class UIApplication {
  static let shared = UIApplication()
  var open = 0
  func beginBackgroundTask() -> Int {
    open += 1
    return open
  }
  func endBackgroundTask(_: Int) { open -= 1 }
}

final class UNPushNotificationTrigger: NSObject {}
final class UNNotificationRequest: NSObject {
  let identifier: String
  let content: UNNotificationContent
  let trigger: NSObject?
  init(identifier: String, content: UNNotificationContent, trigger: NSObject?) {
    (self.identifier, self.content, self.trigger) = (identifier, content, trigger)
  }
}
final class UNNotification: NSObject {
  let request: UNNotificationRequest
  init(_ request: UNNotificationRequest) { self.request = request }
}
final class UNNotificationResponse: NSObject {
  let notification: UNNotification
  let actionIdentifier: String
  init(_ notification: UNNotification, _ action: String) {
    (self.notification, actionIdentifier) = (notification, action)
  }
}
final class UNUserNotificationCenter: @unchecked Sendable {
  private static let shared = UNUserNotificationCenter()
  static func current() -> UNUserNotificationCenter { shared }
  var categories: Set<UNNotificationCategory> = []
  var added: [UNNotificationRequest] = []
  func setNotificationCategories(_ all: Set<UNNotificationCategory>) { categories = all }
  func add(_ request: UNNotificationRequest) async throws { added.append(request) }
}
func pushPath(_ notification: UNNotification) -> String? {
  notification.request.content.userInfo["navigate"] as? String
}

@main @MainActor struct Probe {
  /// The notice that a press posts, or nil without one.
  static func press(
    _ status: UInt16?, _ body: String = "", action: String = "accept", answer: Any? = "17",
    category: String = "swap"
  ) async -> UNNotificationRequest? {
    let content = UNMutableNotificationContent()
    content.title = "Swap"
    content.categoryIdentifier = category
    content.userInfo = ["navigate": "/requests/17"]
    content.userInfo["answer"] = answer
    let request = UNNotificationRequest(
      identifier: "swap-17", content: content, trigger: UNPushNotificationTrigger())
    exactPushSender.next = status.map { ($0, Data(body.utf8)) }
    let center = UNUserNotificationCenter.current()
    center.added = []
    let response = UNNotificationResponse(UNNotification(request), action)
    let taken = await withCheckedContinuation { done in
      if !answerPush(response, { done.resume(returning: true) }) { done.resume(returning: false) }
    }
    precondition(taken == (action == "accept" && category == "swap"), "took another response")
    return center.added.last
  }

  static func main() async {
    declarePushAnswers(AppDelegate())
    let category = UNUserNotificationCenter.current().categories.first!
    precondition(category.identifier == "swap" && category.actions.map(\.title) == ["Accept"])
    precondition(category.actions[0].options == .authenticationRequired, "answers while locked")

    let good = #"{"title":"Accepted","body":"Friday is yours"}"#
    let notice = await press(200, good)!
    precondition(notice.content.title == "Accepted" && notice.content.body == "Friday is yours")
    precondition(
      notice.identifier == "swap-17" && answerNotice(UNNotification(notice)),
      "not the same notification")
    precondition(notice.content.userInfo["navigate"] as? String == "/requests/17", "lost its page")
    precondition(notice.content.categoryIdentifier.isEmpty, "a notice has buttons")
    let parts = exactPushSender.sent[0].components(separatedBy: "\n\n")
    precondition(
      parts[0] == "https://a.example/answers\ncontent-type\napplication/json\nx-app\nrota")
    let body = try! JSONDecoder().decode([String: String].self, from: Data(parts[1].utf8))
    precondition(body == ["action": "accept", "answer": "17"])

    let refused = await press(409, #"{"body":"Taken"}"#)!
    precondition(refused.content.title == "Swap" && refused.content.body == "Taken", "refusal lost")
    let quiet = await press(204)
    precondition(quiet == nil, "an empty answer shows a notice")
    for (status, body) in [
      (nil, ""), (500, good), (302, good), (200, ""), (200, "<html>"), (200, #"{"title":"x"}"#),
      (200, #"{"body":""}"#),
    ] as [(UInt16?, String)] {
      let notice = await press(status, body)
      precondition(notice?.content.body == "Not confirmed", "claimed an outcome: \(body)")
    }
    let sent = exactPushSender.sent.count
    for answer in [nil, 17] as [Any?] {
      let notice = await press(200, good, answer: answer)
      precondition(notice?.content.body == "Not confirmed")
    }
    let tap = await press(200, good, action: UNNotificationDefaultActionIdentifier)
    let other = await press(200, good, category: "other")
    precondition(tap == nil && other == nil)
    precondition(exactPushSender.sent.count == sent, "sent without an answer")
    precondition(UIApplication.shared.open == 0, "a background task stays open")
    print("ok")
  }
}
