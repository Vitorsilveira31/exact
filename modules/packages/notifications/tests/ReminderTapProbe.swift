// Runs the tap routing against stand-ins for the UIKit and notification types that a test
// process cannot create. The declarations of this module hide the imported ones.
import ExactModules
import Foundation
import UserNotifications

@MainActor class UIResponder: NSObject {}
final class AppDelegate: UIResponder {}
@MainActor final class SessionView {
  struct Entry {
    var route: UInt32
    var presented_stack: UInt32 = 0
    var modal_group: UInt32 = 0
  }
  struct Snapshot {
    var entries = [Entry(route: 2)]
  }
  var snapshot: Snapshot? = Snapshot()
  weak var window: UIWindow?
  var isHidden = false
  var alpha = 1.0
  var session: String? = "/imports/42?tab=cards"
  struct Modals {
    var sheet: UIViewController?
    func group(of controller: UIViewController?) -> UInt32? { controller === sheet ? 7 : nil }
  }
  var modals = Modals()
  var fences = 0
  func syncWindowAuthFence() { fences += 1 }
}
@MainActor final class UIViewController {
  var presentedViewController: UIViewController?
  var isBeingDismissed = false
}
@MainActor final class ScreenController {
  var presentedViewController: UIViewController?
  var sessions: [SessionView] = []
  var restorationActivity: NSUserActivity?
  var location = "exact3:///"
  var opened: [String] = []
  func open(_ location: String) {
    precondition(
      sessions.allSatisfy { $0.fences > opened.count }, "opened before the account check")
    opened.append(location)
  }
}
@MainActor final class UIWindow { var rootViewController: AnyObject? }
@MainActor final class SceneDelegate { var window: UIWindow? }
@MainActor final class UISceneSession { var userInfo: [String: Any]? }
@MainActor class UIScene {
  struct ConnectionOptions { var notificationResponse: UNNotificationResponse? }
  enum State { case foregroundActive, background }
  var activationState = State.foregroundActive
  let session = UISceneSession()
  var delegate: AnyObject?
}
final class UIWindowScene: UIScene { var keyWindow: UIWindow? }
@MainActor final class UIApplication {
  enum State { case active, inactive }
  var applicationState = State.active
  static let shared = UIApplication()
  var delegate: AnyObject?
  var connectedScenes: [UIScene] = []
}

let subscribes = true
let exactQuietPushWhenShown = true
let exactPushRoutes = true
let exactPushNotFound: UInt32? = 3
func stringBytes(_ read: (Int) -> String) -> String { read(0) }
func answerNotice(_ notification: UNNotification) -> Bool {
  notification.request.content.userInfo["exact.answered"] != nil
}
func exact_session_url(_ session: String, _: Int) -> String { session }

final class UNNotificationRequest: NSObject {
  let identifier: String
  let content: UNNotificationContent
  let trigger: NSObject?
  init(identifier: String, content: UNNotificationContent, trigger: NSObject?) {
    (self.identifier, self.content, self.trigger) = (identifier, content, trigger)
  }
}
final class UNPushNotificationTrigger: NSObject {}
final class UNNotification: NSObject {
  let request: UNNotificationRequest
  let date: Date
  init(_ request: UNNotificationRequest, _ date: Date) {
    (self.request, self.date) = (request, date)
  }
}
class UNNotificationResponse: NSObject {
  let notification: UNNotification
  let actionIdentifier: String
  let targetScene: UIScene?
  init(_ notification: UNNotification, _ action: String, _ scene: UIScene?) {
    (self.notification, actionIdentifier, targetScene) = (notification, action, scene)
  }
}
final class UNTextInputNotificationResponse: UNNotificationResponse { var userText = "" }
@objc protocol UNUserNotificationCenterDelegate: NSObjectProtocol {
  @objc optional func userNotificationCenter(
    _ center: UNUserNotificationCenter, willPresent notification: UNNotification,
    withCompletionHandler: @escaping @Sendable (UNNotificationPresentationOptions) -> Void)
  @objc optional func userNotificationCenter(
    _ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse,
    withCompletionHandler: @escaping @Sendable () -> Void)
}
final class UNUserNotificationCenter: NSObject, @unchecked Sendable {
  private static let shared = UNUserNotificationCenter()
  static func current() -> UNUserNotificationCenter { shared }
  weak var delegate: (any UNUserNotificationCenterDelegate)?
  struct Settings { let authorizationStatus: UNAuthorizationStatus }
  nonisolated(unsafe) var status = UNAuthorizationStatus.notDetermined
  nonisolated(unsafe) var prompts = 0
  func notificationCategories() async -> Set<UNNotificationCategory> { [] }
  func setNotificationCategories(_ categories: Set<UNNotificationCategory>) {}
  func notificationSettings() async -> Settings { Settings(authorizationStatus: status) }
  func requestAuthorization(options: UNAuthorizationOptions) async throws -> Bool {
    prompts += 1
    return true
  }
  func add(_ request: UNNotificationRequest) async throws {}
  func removePendingNotificationRequests(withIdentifiers identifiers: [String]) {}
  func removeDeliveredNotifications(withIdentifiers identifiers: [String]) {}
}

final class Taps: @unchecked Sendable {
  private let lock = NSLock()
  private var taps: [ExactNotificationTap] = []
  func add(_ tap: ExactNotificationTap) { lock.withLock { taps.append(tap) } }
  var lastReply: String? { lock.withLock { taps.last?.reply } }
  var actions: [String] { lock.withLock { taps.map(\.actionId) } }
}

@main @MainActor struct Probe {
  static let page = "/imports/42?tab=cards#top"

  static func response(
    _ day: Double, id: String = "exact.app.ready", path: String = page,
    action: String = UNNotificationDefaultActionIdentifier, push: Bool = false,
    answered: Bool = false, navigate: String? = nil, in scene: UIScene? = nil
  ) -> UNNotificationResponse {
    let content = UNMutableNotificationContent()
    content.userInfo["exact.tapUrl"] = path
    if answered { content.userInfo["exact.answered"] = true }
    if let navigate { content.userInfo["body"] = ["navigate": navigate] }
    let request = UNNotificationRequest(
      identifier: id, content: content, trigger: push ? UNPushNotificationTrigger() : nil)
    let date = Date(timeIntervalSinceReferenceDate: day * 86_400)
    return UNNotificationResponse(UNNotification(request, date), action, scene)
  }

  /// Returns once the delegate has finished with the response.
  static func deliver(_ response: UNNotificationResponse) async {
    let center = UNUserNotificationCenter.current()
    guard let delegate = center.delegate else { fatalError("no delegate heard the tap") }
    await withCheckedContinuation { done in
      delegate.userNotificationCenter?(center, didReceive: response) { done.resume() }
    }
  }

  static func show(_ screen: ScreenController, in scene: UIWindowScene) {
    let (window, delegate) = (UIWindow(), SceneDelegate())
    window.rootViewController = screen
    scene.keyWindow = window
    delegate.window = window
    scene.delegate = delegate
    if !UIApplication.shared.connectedScenes.contains(where: { $0 === scene }) {
      UIApplication.shared.connectedScenes.append(scene)
    }
  }

  static func main() async {
    let app = AppDelegate()
    UIApplication.shared.delegate = app
    receiveReminderTaps(app)

    // The scene of the tap is known but has no window yet.
    let (scene, screen) = (UIWindowScene(), ScreenController())
    await deliver(response(1, in: scene))
    let nothing = UIScene.ConnectionOptions()
    precondition(reminderLocation(scene, nothing) == page, "a tap before the first window was lost")
    precondition(reminderLocation(UIWindowScene(), nothing) == nil, "two windows took one tap")

    // The connection and the delegate describe one delivery. The page is not open yet.
    let second = UIScene.ConnectionOptions(notificationResponse: response(2))
    precondition(reminderLocation(scene, second) == page, "the connection lost its tap")
    show(screen, in: scene)
    screen.restorationActivity = NSUserActivity(activityType: "page")
    await deliver(response(2))
    precondition(screen.location == "exact3:///", "one delivery opened twice")
    await deliver(response(3))
    precondition(
      screen.location == page && screen.restorationActivity == nil,
      "a tap before the first page was lost")

    let session = SessionView()
    session.window = scene.keyWindow
    screen.sessions = [session]
    let center = UNUserNotificationCenter.current()
    let refused: [(UNNotificationResponse, String)] = [
      (response(4, action: UNNotificationDismissActionIdentifier), "another action opened a page"),
      (response(4, push: true), "a push opened a page"),
      (response(4, id: "other"), "a foreign notification opened a page"),
      (response(4, path: "https://example.org/x"), "an address opened as a page"),
    ]
    for (response, message) in refused {
      await deliver(response)
      precondition(screen.opened.isEmpty, message)
    }

    // A window installs the router, which hands on only what opens a page.
    let taps = Taps()
    let notifications = ExactNotificationsSession(
      sessionId: 7, generation: 1, allowedSchemes: ["https"], allowedHosts: [],
      onTap: { taps.add($0) })
    precondition(center.delegate !== app)
    let own = notifications.scopedIdentifier(for: "ready")
    await deliver(response(5, id: own, action: "later"))
    await deliver(response(5, id: own, path: "https://example.org/x"))
    precondition(
      taps.actions == ["later", UNNotificationDefaultActionIdentifier], "`onTap` missed a response")
    for (response, message) in refused {
      await deliver(response)
      precondition(screen.opened.isEmpty, message)
    }
    await deliver(response(6))
    await deliver(response(6))
    precondition(screen.opened == [page], "one delivery opened twice")
    await deliver(response(7))
    precondition(screen.opened == [page, page], "a later delivery did not open")
    precondition(taps.actions.count == 2 && session.fences == 2)

    let reply = UNTextInputNotificationResponse(response(8, id: own).notification, "reply", scene)
    reply.userText = "Gate"
    await deliver(reply)
    precondition(taps.actions.count == 3 && taps.lastReply == "Gate", "reply lost")

    let shown: UNNotificationPresentationOptions = [.badge, .banner, .list, .sound]
    func check(
      _ path: String?, _ expected: UNNotificationPresentationOptions, _ message: String,
      answered: Bool = false
    ) async {
      let note = response(8, id: "remote", push: !answered, answered: answered, navigate: path)
        .notification
      let options = await withCheckedContinuation { done in
        center.delegate!.userNotificationCenter!(center, willPresent: note) {
          done.resume(returning: $0)
        }
      }
      precondition(options == expected, message)
    }
    let route = session.session
    if !subscribes || !exactQuietPushWhenShown {
      await check(page, subscribes ? shown : [], "wrong default presentation")
      let tap = ReminderTap(response(9, id: "remote", push: true, navigate: page))
      precondition((tap != nil) == (subscribes && exactPushRoutes), "wrong tap policy")
      print("ok")
      return
    }
    for bad in ["/a/../x", "/%2E%2e/x", "/" + String(repeating: "x", count: 2048)] {
      for remote in [false, true] {
        let tap = response(8, path: bad, push: remote, navigate: bad)
        precondition(
          ReminderTap(tap) == nil, "accepted invalid path, push=\(remote), bytes=\(bad.utf8.count)")
      }
    }
    session.session = "/missing"
    session.snapshot?.entries = [.init(route: 3)]
    await check("/missing", shown, "unknown route hidden")
    session.session = route
    session.snapshot?.entries = [.init(route: 2)]
    session.session = "/imports%2F42"
    await check("/imports/42", shown, "encoded separator")
    session.session = "/imports/42?page=2&tab=cards"
    await check("/imports/%34%32?tab=c%61rds&page=2", [], "encoding")
    await check("/imports/42?tab=cards&page=2", [], "query order")
    await check("/imports/42/?page=2&tab=cards", shown, "trailing slash")
    session.session = route
    session.snapshot?.entries = [.init(route: 2, presented_stack: 1, modal_group: 7)]
    session.modals.sheet = UIViewController()
    screen.presentedViewController = session.modals.sheet
    await check(page, [], "sheet")
    screen.presentedViewController = UIViewController()
    await check(page, shown, "foreign controller")
    screen.presentedViewController = nil
    session.snapshot?.entries = [.init(route: 2)]
    let other = UIWindowScene()
    let inbox = ScreenController()
    show(inbox, in: other)
    let secondSession = SessionView()
    secondSession.window = other.keyWindow
    secondSession.session = "/"
    inbox.sessions = [secondSession]
    scene.activationState = .background
    await check(page, shown, "background window hid a push")
    await check("/", [], "active window missed a push")
    other.activationState = .background
    scene.activationState = .foregroundActive
    await check(nil, shown, "push without a path hidden")
    await check("/imports/42?tab=other", shown, "different query hidden")
    UIApplication.shared.applicationState = .inactive
    await check(page, shown, "inactive app hid a push")
    UIApplication.shared.applicationState = .active
    await check(page, [], "same page shown")
    await check(page, shown, "the outcome of a press hidden", answered: true)
    let remote = response(9, id: "remote", push: true, navigate: page)
    await deliver(remote)
    await deliver(remote)
    precondition(
      screen.opened.count == 3 && screen.opened.last == page, "push tap lost or repeated")
    await deliver(response(10, id: "remote", answered: true, navigate: page))
    precondition(screen.opened.count == 4, "the outcome of a press opened no page")

    await notifications.destroy().value
    precondition(center.delegate === app, "the last window took the delegate with it")
    print("ok")
  }
}
