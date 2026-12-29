@MainActor func exact_app_module_activation(
  _ view: SessionView, _ package: String, _ name: String, _ bytes: UnsafePointer<UInt8>?,
  _ count: Int
) -> Bool {
  precondition(package == "@exact/notifications" && name == "notificationclick")
  let data = Data(bytes: bytes!, count: count)
  view.answers.append(try! JSONDecoder().decode([String: String].self, from: data))
  return true
}

extension SessionView {
  var session: SessionView? { self }
  func take() {}
}

#if os(macOS)
  @MainActor final class SessionView: NSObject {
    let sessionId: UInt64 = 2
    var answers: [[String: String]] = []
  }

  extension Probe {
    static func main() async {
      let app = ExactMacAppDelegate()
      NSApplication.shared.delegate = app
      let center = UNUserNotificationCenter.current()
      receiveMacClicks(app)
      precondition(center.delegate === app, "missing Mac delegate")
      let view = SessionView()
      readyForClicks(view)
      let hidden = NSWindow()
      app.keptWindow.window = hidden
      await deliver("", action: UNNotificationDefaultActionIdentifier, to: center)
      precondition(view.answers.count == 1 && view.answers[0]["id"] == "tea", "missing Mac click")
      precondition(hidden.title == "shown", "window stayed hidden")
      await deliver("/timers/1", action: UNNotificationDefaultActionIdentifier, to: center)
      precondition(app.opened == ["/timers/1"] && view.answers.count == 1, "lost Mac route")
      print("ok")
    }
  }
#else
  extension Probe {
    static func main() async {
      let app = AppDelegate()
      UIApplication.shared.delegate = app
      receiveReminderTaps(app)
      let id = "exact.7.1.gate.1"
      let answer = response(1, id: id, action: "approve")
      await deliver(answer)
      await deliver(response(2, id: id, action: "approve"))

      let view = SessionView()
      readyForClicks(view)
      precondition(
        view.answers.map { $0["action"] } == ["approve", "approve"], "early answer lost")
      _ = reminderLocation(UIWindowScene(), .init(notificationResponse: answer))
      precondition(view.answers.count == 2, "duplicate delivery")
      let peer = SessionView()
      peer.identity = 8
      readyForClicks(peer)
      await deliver(response(2, id: "exact.8.1.peer", path: ""))
      precondition(peer.answers.first?["id"] == "peer")
      let reply = UNTextInputNotificationResponse(response(3, id: id).notification, "reply", nil)
      reply.userText = "Gate"
      await deliver(reply)
      await deliver(response(4, id: id, path: ""))
      await deliver(response(5, id: id, action: UNNotificationDismissActionIdentifier))
      precondition(view.answers.count == 4)
      precondition(
        view.answers[2] == ["action": "reply", "reply": "Gate", "id": "gate.1", "data": "{}"])
      precondition(view.answers[3]["action"] == "")
      let scene = UIWindowScene()
      let screen = ScreenController()
      show(screen, in: scene)
      await deliver(response(6, in: scene))
      precondition(screen.location == page && view.answers.count == 4, "lost route")
      await deliver(response(7, id: "exact.1.1.old", path: ""))
      precondition(view.answers.last?["id"] == "old", "stale owner blocked click")

      let next = AppDelegate()
      UIApplication.shared.delegate = next
      receiveReminderTaps(next)
      let current = SessionView()
      current.identity = 2
      await deliver(response(8, id: "exact.1.1.cold", path: ""))
      readyForClicks(current)
      precondition(current.answers.first?["id"] == "cold")
      await deliver(response(9, id: "exact.1.1.warm", path: ""))
      precondition(current.answers.last?["id"] == "warm")
      for day in 1...125 {
        await deliver(response(Double(day), path: ""))
      }
      let last = response(130, path: "")
      _ = reminderLocation(scene, .init(notificationResponse: last))
      await deliver(response(131, path: ""))
      await deliver(last)
      precondition(current.answers.count == 129, "delivery paired twice")
      print("ok")
    }
  }
#endif
