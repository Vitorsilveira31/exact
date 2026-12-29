// ExactNotifications: iOS Swift 6 local reminders & tap-to-URL adapter for
// `@exact/notifications` (`local` Beta slice, LLP 1209.003 D1/D2, LLP 1172.008 E2/E9).
// Session-scoped (zero process-wide mutable state, P12); one cooperative forwarding delegate
// per notification center chains to the app's prior delegate (never replaces
// UIApplication.delegate).

import ExactAppModules
import ExactModules
import Foundation
import UserNotifications

#if os(iOS)
  import UIKit
#elseif os(macOS)
  import AppKit
#endif

/// The start of the identifier of every request that this package adds.
private let exactReminderPrefix = "exact."

/// The identifier of a reminder that belongs to the app. The first part of a session's
/// identifiers is a number, so the two never meet.
func exactAppReminder(_ id: String) -> String { "\(exactReminderPrefix)app.\(id)" }

/// When the system shows a reminder. A reminder with a time belongs to the app, so it stays
/// when the session that scheduled it ends.
public enum ExactReminderTime: Sendable, Equatable {
  case at(Date)
  case daily(hour: Int, minute: Int)

  /// Reads the options `at` and `daily` of a call. Without either, the reminder has no time.
  init?(at: Double?, daily: String?) throws {
    switch (at, daily) {
    case (nil, nil): return nil
    case (let at?, nil):
      // The range of a JavaScript Date.
      guard abs(at) <= 8.64e15 else {
        throw ModuleCallError.invalidArgument(field: "at", detail: "at must be epoch milliseconds")
      }
      self = .at(Date(timeIntervalSince1970: at / 1000))
    case (nil, let daily?):
      let parts = daily.split(separator: ":", omittingEmptySubsequences: false)
      let digits = UInt8(ascii: "0")...UInt8(ascii: "9")
      guard parts.count == 2,
        parts.allSatisfy({ $0.utf8.count == 2 && $0.utf8.allSatisfy(digits.contains) }),
        let hour = UInt8(parts[0]), hour < 24, let minute = UInt8(parts[1]), minute < 60
      else {
        throw ModuleCallError.invalidArgument(
          field: "daily", detail: "daily must be a time from 00:00 to 23:59")
      }
      self = .daily(hour: Int(hour), minute: Int(minute))
    case (_?, _?):
      throw ModuleCallError.invalidArgument(field: "daily", detail: "pass at or daily, not both")
    }
  }

  /// Nil shows the reminder at once, as for a time in the past.
  func trigger(now: Date = Date()) -> UNNotificationTrigger? {
    switch self {
    case .at(let date):
      let wait = date.timeIntervalSince(now)
      if wait <= 0 { return nil }
      // A calendar trigger counts whole seconds, and one in the past never fires.
      if wait < 60 { return UNTimeIntervalNotificationTrigger(timeInterval: wait, repeats: false) }
      var calendar = Calendar(identifier: .gregorian)
      calendar.timeZone = .gmt
      var parts = calendar.dateComponents(
        [.year, .month, .day, .hour, .minute, .second],
        from: Date(timeIntervalSince1970: date.timeIntervalSince1970.rounded(.up)))
      (parts.calendar, parts.timeZone) = (calendar, calendar.timeZone)
      return UNCalendarNotificationTrigger(dateMatching: parts, repeats: false)
    case .daily(let hour, let minute):
      // Without a time zone, the parts follow the clock of the device.
      return UNCalendarNotificationTrigger(
        dateMatching: DateComponents(hour: hour, minute: minute), repeats: true)
    }
  }
}

public struct ExactLocalReminder: Sendable, Equatable {
  public let id: String
  public let title: String
  public let body: String
  public let time: ExactReminderTime?
  public let tapUrl: String?

  public init(
    id: String,
    title: String,
    body: String,
    time: ExactReminderTime? = nil,
    tapUrl: String? = nil
  ) {
    self.id = id
    self.title = title
    self.body = body
    self.time = time
    self.tapUrl = tapUrl
  }
}

public struct ExactNotificationTap: Sendable, Equatable {
  public let notificationId: String
  public let actionId: String
  public let reply: String?
  public let tapUrl: String?

  public init(notificationId: String, actionId: String, tapUrl: String?, reply: String? = nil) {
    self.notificationId = notificationId
    self.actionId = actionId
    self.reply = reply
    self.tapUrl = tapUrl
  }
}

/// Validates tap-to-URL payloads against session-scoped scheme and host allowlists.
/// Matches the Rust `validate_tap_url` rules: raw characters are checked before parsing,
/// and credentials, dangerous schemes, foreign hosts and traversal are refused.
public func exactValidateNotificationTapUrl(
  _ raw: String,
  allowedSchemes: Set<String>,
  allowedHosts: Set<String>
) throws -> URL {
  let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines)
  guard !trimmed.isEmpty, trimmed.utf8.count <= 2048 else {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "tap URL must be 1..=2048 bytes"
    )
  }
  let hasForbiddenByte = trimmed.utf8.contains { byte in
    byte < 0x20 || byte == 0x7f || byte == UInt8(ascii: "\\") || byte == UInt8(ascii: " ")
  }
  if hasForbiddenByte || trimmed.unicodeScalars.contains(where: { $0.properties.isWhitespace }) {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "tap URL contains whitespace, backslashes, or control characters"
    )
  }
  if let sepRange = trimmed.range(of: "://") {
    let afterScheme = trimmed[sepRange.upperBound...]
    if let pathStart = afterScheme.firstIndex(where: { $0 == "/" || $0 == "?" || $0 == "#" }),
      afterScheme[pathStart] == "/"
    {
      let pathTail = afterScheme[pathStart...]
      let rawPath =
        pathTail.split(whereSeparator: { $0 == "?" || $0 == "#" }).first.map(String.init) ?? ""
      if exactHasDotSegmentTraversal(rawPath) {
        throw ModuleCallError.invalidArgument(
          field: "tapUrl",
          detail: "tap URL path must not contain traversal segments"
        )
      }
    }
  }
  let parsed: URL?
  if #available(iOS 17, macOS 14, *) {
    parsed = URL(string: trimmed, encodingInvalidCharacters: false)
  } else {
    parsed = URL(string: trimmed)
  }
  guard let url = parsed, url.absoluteString == trimmed,
    let scheme = url.scheme?.lowercased()
  else {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "tap URL must be a well-formed URI with an explicit scheme"
    )
  }
  if ["javascript", "data", "file", "vbscript"].contains(scheme) {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "forbidden tap URL scheme \(scheme)"
    )
  }
  guard allowedSchemes.contains(scheme) else {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "scheme \(scheme) is not in the session allowlist"
    )
  }
  if url.user != nil || url.password != nil {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "tap URL authority must be a bare host without credentials"
    )
  }
  guard let host = url.host?.lowercased(), !host.isEmpty else {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "tap URL must include a non-empty host"
    )
  }
  if !allowedHosts.isEmpty, !allowedHosts.contains(host) {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "host \(host) is outside the session allowlist"
    )
  }
  if url.pathComponents.contains("..") || url.pathComponents.contains(".")
    || exactHasDotSegmentTraversal(url.path)
  {
    throw ModuleCallError.invalidArgument(
      field: "tapUrl",
      detail: "tap URL path must not contain traversal segments"
    )
  }
  return url
}

// PushRequest.swift supplies the concrete overload in apps that subscribe.
private func remoteRequest(_: some NSObject) -> Bool { false }

extension UNNotificationResponse {
  /// The app path that this response opens. Nil for a push, for an action other than the tap
  /// itself and for a reminder without a path.
  public var exactReminderPath: String? {
    let request = notification.request
    guard actionIdentifier == UNNotificationDefaultActionIdentifier,
      request.identifier.hasPrefix(exactReminderPrefix),
      !(request.trigger is UNPushNotificationTrigger),
      let path = request.content.userInfo["exact.tapUrl"] as? String
    else { return nil }
    return try? exactValidateReminderPath(path)
  }
}

/// The notification center calls a session and its router make.
public protocol ExactNotificationCenter: AnyObject, Sendable {
  var delegate: (any UNUserNotificationCenterDelegate)? { get set }
  func requestAuthorization(options: UNAuthorizationOptions) async throws -> Bool
  func add(_ request: UNNotificationRequest) async throws
  func removePendingNotificationRequests(withIdentifiers identifiers: [String])
  func removeDeliveredNotifications(withIdentifiers identifiers: [String])
}

extension UNUserNotificationCenter: ExactNotificationCenter {}

extension ExactNotificationCenter {
  /// Removes the requests that wait and the notifications on screen.
  func withdraw(_ identifiers: [String]) {
    removePendingNotificationRequests(withIdentifiers: identifiers)
    removeDeliveredNotifications(withIdentifiers: identifiers)
  }
}

/// Per-session route: answers only for requests prefixed for one `(sessionId, generation)`.
public final class ExactNotificationsDelegateProxy: @unchecked Sendable {
  private let lock = NSLock()
  let prefix: String
  private let allowedSchemes: Set<String>
  private let allowedHosts: Set<String>
  private var onTap: (@Sendable (ExactNotificationTap) -> Void)?

  public init(
    sessionId: UInt64,
    generation: UInt64,
    allowedSchemes: Set<String>,
    allowedHosts: Set<String>,
    onTap: @escaping @Sendable (ExactNotificationTap) -> Void
  ) {
    self.prefix = "\(exactReminderPrefix)\(sessionId).\(generation)."
    self.allowedSchemes = Set(allowedSchemes.map { $0.lowercased() })
    self.allowedHosts = Set(allowedHosts.map { $0.lowercased() })
    self.onTap = onTap
  }

  public func detach() {
    lock.withLock { onTap = nil }
  }

  func handle(identifier fullId: String, actionId: String, rawUrl: String?, reply: String?) {
    let localId = String(fullId.dropFirst(prefix.count))
    let validatedUrl = rawUrl.flatMap {
      try? exactValidateNotificationTapUrl(
        $0,
        allowedSchemes: allowedSchemes,
        allowedHosts: allowedHosts
      ).absoluteString
    }
    let handler = lock.withLock { onTap }
    handler?(
      ExactNotificationTap(
        notificationId: localId, actionId: actionId, tapUrl: validatedUrl, reply: reply)
    )
  }
}

/// Cooperative forwarding delegate, one per notification center. It shows this package's
/// reminders while the app is in front, where the system shows nothing without a delegate. A tap
/// goes to the session whose prefix the identifier carries; everything else goes to the
/// delegate the app installed before. The prior delegate is restored when the last
/// member leaves.
///
/// Finding the installed router, changing its members and installing or restoring
/// the center's delegate all run on the main actor, so two sessions joining or leaving at once
/// see one router and one prior delegate. The lock guards the routes, each session's state
/// and the calls that can still change a request on this center.
public final class ExactNotificationsCenterRouter: NSObject, UNUserNotificationCenterDelegate,
  @unchecked Sendable
{
  fileprivate let lock = NSLock()
  fileprivate var nextCall: UInt64 = 0
  fileprivate var pending: [String: [UInt64]] = [:]
  fileprivate var posting: [String: [CheckedContinuation<Void, Never>]] = [:]
  private weak var prior: UNUserNotificationCenterDelegate?
  private var routes: [String: ExactNotificationsDelegateProxy] = [:]
  /// The windows and sessions that joined.
  @MainActor private var members = 0

  /// The app delegate, when it opens the pages of reminders.
  private weak var reminderDelegate: UNUserNotificationCenterDelegate?

  @MainActor private init(prior: UNUserNotificationCenterDelegate?) {
    self.prior = prior
    #if os(iOS)
      reminderDelegate = UIApplication.shared.delegate as? UNUserNotificationCenterDelegate
    #elseif os(macOS)
      reminderDelegate = NSApp?.delegate as? UNUserNotificationCenterDelegate
    #endif
    super.init()
  }

  /// Only an accepted change supersedes earlier calls. A later call can still fail
  /// or lose its window while it waits for permission or its turn to post.
  fileprivate func commit(_ call: UInt64, for id: String) -> Bool {
    guard let index = pending[id]?.firstIndex(of: call) else { return false }
    pending[id]?.removeFirst(index)
    return true
  }

  func hasWaitingPost(for id: String) -> Bool {
    lock.withLock { posting[id]?.isEmpty == false }
  }

  /// Joins the center's router, installing one that chains to the current delegate. The member
  /// receives taps through `proxy`.
  @MainActor
  static func attach(
    _ proxy: ExactNotificationsDelegateProxy? = nil, to center: any ExactNotificationCenter
  )
    -> ExactNotificationsCenterRouter
  {
    let router =
      (center.delegate as? ExactNotificationsCenterRouter)
      ?? ExactNotificationsCenterRouter(prior: center.delegate)
    router.members += 1
    if let proxy { router.lock.withLock { router.routes[proxy.prefix] = proxy } }
    center.delegate = router
    return router
  }

  /// Leaves the router; the last member out restores the prior delegate.
  @MainActor
  func detach(
    _ proxy: ExactNotificationsDelegateProxy? = nil, from center: any ExactNotificationCenter
  ) {
    members -= 1
    if let proxy { lock.withLock { _ = routes.removeValue(forKey: proxy.prefix) } }
    if members == 0, center.delegate === self {
      center.delegate = prior
    }
  }

  private func route(for identifier: String) -> ExactNotificationsDelegateProxy? {
    lock.withLock { routes.first { identifier.hasPrefix($0.key) }?.value }
  }

  /// Hands a response to the session whose prefix `identifier` carries; false when none does.
  func deliverTap(
    identifier: String, actionId: String, userInfo: [AnyHashable: Any], reply: String? = nil
  ) -> Bool {
    guard let proxy = route(for: identifier) else { return false }
    proxy.handle(
      identifier: identifier,
      actionId: actionId,
      rawUrl: userInfo["exact.tapUrl"] as? String, reply: reply
    )
    return true
  }

  /// How a notification shows while the app is in front. Nil when this package did not add it.
  func presentation(of identifier: String) -> UNNotificationPresentationOptions? {
    identifier.hasPrefix(exactReminderPrefix) ? [.banner, .list, .sound] : nil
  }

  public func userNotificationCenter(
    _ center: UNUserNotificationCenter,
    willPresent notification: UNNotification,
    withCompletionHandler completionHandler:
      @escaping @Sendable (UNNotificationPresentationOptions) -> Void
  ) {
    if !remoteRequest(notification.request),
      let shown = presentation(of: notification.request.identifier)
    {
      completionHandler(shown)
    } else if let prior,
      prior.responds(
        to: #selector(Self.userNotificationCenter(_:willPresent:withCompletionHandler:)))
    {
      prior.userNotificationCenter?(
        center,
        willPresent: notification,
        withCompletionHandler: completionHandler
      )
    } else {
      completionHandler([])
    }
  }

  public func userNotificationCenter(
    _ center: UNUserNotificationCenter,
    didReceive response: UNNotificationResponse,
    withCompletionHandler completionHandler: @escaping @Sendable () -> Void
  ) {
    let request = response.notification.request
    if remoteRequest(request) || response.exactReminderPath != nil
      || (request.identifier.hasPrefix(exactReminderPrefix)
        && route(for: request.identifier) == nil),
      let reminderDelegate,
      reminderDelegate.responds(
        to: #selector(Self.userNotificationCenter(_:didReceive:withCompletionHandler:)))
    {
      reminderDelegate.userNotificationCenter?(
        center, didReceive: response, withCompletionHandler: completionHandler)
    } else if deliverTap(
      identifier: request.identifier,
      actionId: response.actionIdentifier,
      userInfo: request.content.userInfo,
      reply: (response as? UNTextInputNotificationResponse)?.userText
    ) || request.identifier.hasPrefix(exactReminderPrefix) {
      completionHandler()
    } else if let prior,
      prior.responds(
        to: #selector(Self.userNotificationCenter(_:didReceive:withCompletionHandler:)))
    {
      prior.userNotificationCenter?(
        center,
        didReceive: response,
        withCompletionHandler: completionHandler
      )
    } else {
      completionHandler()
    }
  }
}

/// Session-scoped iOS local notifications adapter (`@exact/notifications`, `local` slice)
/// conforming directly to the schema-generated `ExactNotificationsLocalSlice` protocol.
public final class ExactNotificationsSession: ExactNotificationsLocalSlice, @unchecked Sendable {
  public let packageId = "@exact/notifications"
  public let sliceName = "local"

  private var lock: NSLock { router.lock }
  private let sessionId: UInt64
  private let generation: UInt64
  private let allowedSchemes: Set<String>
  private let allowedHosts: Set<String>
  private var center: (any ExactNotificationCenter)?
  private var delegateProxy: ExactNotificationsDelegateProxy?
  private let router: ExactNotificationsCenterRouter
  /// The requests that leave with the session. One with a time is not among them.
  private var scheduledIdentifiers: Set<String> = []
  private var destroyed: Bool { center == nil }
  /// Posts that passed the destroyed check and have not yet been recorded or swept, and the
  /// teardowns waiting for them.
  private var postsInFlight = 0
  private var drainWaiters: [CheckedContinuation<Void, Never>] = []

  /// Joins the center's router before returning, so a notification response the center
  /// delivers as soon as the session exists, such as the tap that cold-launched the app,
  /// reaches `onTap`. Even without a tap handler the session joins to coordinate reminders.
  /// Call `destroy()` when the session ends so the last one restores the prior delegate.
  @MainActor
  public init(
    sessionId: UInt64,
    generation: UInt64,
    allowedSchemes: Set<String>,
    allowedHosts: Set<String>,
    center: any ExactNotificationCenter = UNUserNotificationCenter.current(),
    onTap: (@Sendable (ExactNotificationTap) -> Void)? = nil
  ) {
    self.sessionId = sessionId
    self.generation = generation
    self.allowedSchemes = Set(allowedSchemes.map { $0.lowercased() })
    self.allowedHosts = Set(allowedHosts.map { $0.lowercased() })
    self.center = center
    var proxy: ExactNotificationsDelegateProxy?
    if let onTap {
      proxy = ExactNotificationsDelegateProxy(
        sessionId: sessionId,
        generation: generation,
        allowedSchemes: self.allowedSchemes,
        allowedHosts: self.allowedHosts,
        onTap: onTap
      )
    }
    self.delegateProxy = proxy
    self.router = ExactNotificationsCenterRouter.attach(proxy, to: center)
  }

  public func scopedIdentifier(for id: String) -> String {
    "exact.\(sessionId).\(generation).\(id)"
  }

  private typealias Identifiers = (added: String, replaced: String)

  private func identifiers(for id: String, lasting: Bool) -> Identifiers {
    let (own, app) = (scopedIdentifier(for: id), exactAppReminder(id))
    return lasting ? (app, own) : (own, app)
  }

  /// Claim both requests under the center's lock. Only the app identifier is shared
  /// across windows. Another window can supersede the withdrawal alone.
  private func claim(_ ids: Identifiers) -> UInt64 {
    router.nextCall &+= 1
    router.pending[ids.added, default: []].append(router.nextCall)
    router.pending[ids.replaced, default: []].append(router.nextCall)
    return router.nextCall
  }

  private func release(_ ids: Identifiers, _ call: UInt64) {
    lock.withLock {
      for id in [ids.added, ids.replaced] {
        router.pending[id]?.removeAll { $0 == call }
        if router.pending[id]?.isEmpty == true { router.pending[id] = nil }
      }
    }
  }

  /// A call that asks for permission claims its identifiers before the prompt opens.
  public func scheduleLocal(
    _ reminder: ExactLocalReminder,
    context: CallContext,
    claimed: UInt64? = nil
  ) async throws {
    try await post(reminder, context: context, claimed: claimed, prepare: nil)
  }

  var hasTapHandler: Bool { lock.withLock { delegateProxy != nil } }

  func checkPost(_ request: String, call: UInt64, context: CallContext) throws {
    try lock.withLock {
      guard !destroyed, router.pending[request]?.contains(call) == true else {
        throw ModuleCallError.cancelled(requestId: context.requestId)
      }
    }
  }

  func post(
    _ reminder: ExactLocalReminder, context: CallContext, claimed: UInt64?,
    prepare: ((any ExactNotificationCenter, String, UInt64) async throws -> String)?
  ) async throws {
    guard context.sessionId == sessionId, context.generation == generation else {
      throw ModuleCallError.staleLease(leaseId: context.requestId)
    }
    if reminder.id.isEmpty || reminder.id.utf8.count > 128 {
      throw ModuleCallError.invalidArgument(
        field: "id",
        detail: "reminder id must be 1..=128 bytes"
      )
    }
    var validatedTapUrl: String?
    if let tapUrl = reminder.tapUrl, tapUrl.hasPrefix("/") {
      validatedTapUrl = try exactValidateReminderPath(tapUrl)
    } else if let tapUrl = reminder.tapUrl {
      validatedTapUrl = try exactValidateNotificationTapUrl(
        tapUrl,
        allowedSchemes: allowedSchemes,
        allowedHosts: allowedHosts
      ).absoluteString
    }

    let ids = identifiers(for: reminder.id, lasting: reminder.time != nil)
    let (targetCenter, call): (any ExactNotificationCenter, UInt64) = try lock.withLock {
      guard let center else { throw ModuleCallError.cancelled(requestId: context.requestId) }
      return (center, claimed ?? claim(ids))
    }
    defer { if claimed == nil { release(ids, call) } }
    try await acquire(ids.added, request: ids.added, call: call, context: context)
    defer { postSettled(ids.added) }

    let content = UNMutableNotificationContent()
    if let prepare {
      content.categoryIdentifier = try await prepare(targetCenter, ids.added, call)
    }
    content.title = reminder.title
    content.body = reminder.body
    content.sound = .default
    if let validatedTapUrl {
      content.userInfo["exact.tapUrl"] = validatedTapUrl
    }

    let trigger = reminder.time?.trigger()
    let request = UNNotificationRequest(identifier: ids.added, content: content, trigger: trigger)
    // The system replaces a shown reminder only when the new one shows.
    if trigger != nil { targetCenter.removeDeliveredNotifications(withIdentifiers: [ids.added]) }
    try await targetCenter.add(request)
    try lock.withLock {
      let owned = !destroyed || reminder.time != nil
      guard owned, router.commit(call, for: ids.added) else {
        targetCenter.withdraw([ids.added])
        throw ModuleCallError.cancelled(requestId: context.requestId)
      }
      if reminder.time == nil { scheduledIdentifiers.insert(ids.added) }
      if router.commit(call, for: ids.replaced) { targetCenter.withdraw([ids.replaced]) }
    }
  }

  // Request identifiers all start with "exact.".
  var categoryLock: String { "categories" }

  func releaseCategories() {
    let waiting = lock.withLock { router.posting.removeValue(forKey: categoryLock) ?? [] }
    for waiter in waiting { waiter.resume() }
  }

  func acquire(
    _ id: String, request: String, call: UInt64, context: CallContext
  ) async throws {
    while true {
      let ready = try lock.withLock {
        guard !destroyed, router.pending[request]?.contains(call) == true else {
          throw ModuleCallError.cancelled(requestId: context.requestId)
        }
        guard router.posting[id] == nil else { return false }
        router.posting[id] = []
        if id == request { postsInFlight += 1 }
        return true
      }
      if ready { return }
      await withCheckedContinuation { waiter in
        let queued = lock.withLock { router.posting[id]?.append(waiter) != nil }
        if !queued { waiter.resume() }
      }
      try Task.checkCancellation()
    }
  }

  private func postSettled(_ id: String) {
    let waiters: [CheckedContinuation<Void, Never>] = lock.withLock {
      var waiting = router.posting.removeValue(forKey: id) ?? []
      postsInFlight -= 1
      if postsInFlight == 0 {
        waiting += drainWaiters
        drainWaiters.removeAll()
      }
      return waiting
    }
    for waiter in waiters { waiter.resume() }
  }

  /// Returns once every post that passed its check has been recorded or swept.
  private func postsDrained() async {
    await withCheckedContinuation { (waiter: CheckedContinuation<Void, Never>) in
      let drained = lock.withLock {
        if postsInFlight == 0 { return true }
        drainWaiters.append(waiter)
        return false
      }
      if drained { waiter.resume() }
    }
  }

  /// Removes this session's reminder and the one with a time that any session of the app left.
  public func cancelLocal(id: String, context: CallContext) throws {
    guard context.sessionId == sessionId, context.generation == generation else {
      throw ModuleCallError.staleLease(leaseId: context.requestId)
    }
    let own = scopedIdentifier(for: id)
    try lock.withLock {
      guard let center else { throw ModuleCallError.cancelled(requestId: context.requestId) }
      scheduledIdentifiers.remove(own)
      let app = exactAppReminder(id)
      router.pending[own] = nil
      router.pending[app] = nil
      center.withdraw([own, app])
    }
  }

  public func scheduleLocal(
    context: CallContext,
    args: ExactNotifications_ScheduleLocalArgs
  ) async throws {
    try args.validate()
    let time = try ExactReminderTime(at: args.at, daily: args.daily)
    // Refuse an external destination before asking for permission.
    let path = try args.tapUrl.map(exactValidateReminderPath)
    let reminder = ExactLocalReminder(
      id: args.id, title: args.title, body: args.body ?? "", time: time, tapUrl: path)
    guard args.requestPermission == true else {
      return try await scheduleLocal(reminder, context: context)
    }
    guard context.sessionId == sessionId, context.generation == generation else {
      throw ModuleCallError.staleLease(leaseId: context.requestId)
    }
    guard context.userActivation, context.foreground else {
      throw ModuleCallError.grantDenied(capability: "userActivation")
    }
    let ids = identifiers(for: args.id, lasting: time != nil)
    let (target, call): (any ExactNotificationCenter, UInt64) = try lock.withLock {
      guard let center else { throw ModuleCallError.cancelled(requestId: context.requestId) }
      return (center, claim(ids))
    }
    defer { release(ids, call) }
    #if os(macOS)
      // The prompt cannot show in such a run, and macOS would keep the missing answer as a refusal.
      if ProcessInfo.processInfo.arguments.contains("--exact-background"),
        let system = target as? UNUserNotificationCenter,
        await system.notificationSettings().authorizationStatus == .notDetermined
      {
        let why = "a run with --exact-background cannot ask. Allow notifications in a normal run."
        NSLog("Exact refused scheduleLocal: %@", why)
        throw ModuleCallError.permissionDenied(detail: why)
      }
    #endif
    guard try await target.requestAuthorization(options: [.alert, .sound, .badge]) else {
      throw ModuleCallError.permissionDenied(detail: "Notifications are off.")
    }
    try Task.checkCancellation()
    try await scheduleLocal(reminder, context: context, claimed: call)
  }

  public func destroy(sessionId: UInt64) async {
    guard sessionId == self.sessionId else { return }
    await destroy().value
  }

  /// Detaches delegate handlers and cancels only notifications belonging to this session. A
  /// reminder with a time belongs to the app.
  /// Taps stop at once; the returned task completes when the session has left the router and
  /// every post that passed its check before teardown has been swept from the center.
  @discardableResult
  public func destroy() -> Task<Void, Never> {
    let (targetCenter, ids, proxy) = lock.withLock {
      defer {
        center = nil
        delegateProxy = nil
        scheduledIdentifiers.removeAll()
      }
      return (center, Array(scheduledIdentifiers), delegateProxy)
    }
    proxy?.detach()
    if !ids.isEmpty {
      targetCenter?.withdraw(ids)
    }
    return Task { @MainActor in
      await self.postsDrained()
      if let targetCenter { self.router.detach(proxy, from: targetCenter) }
    }
  }
}

final class ExactNotificationsModule: ExactModule {
  var cancelPush: (() -> Void)?
  private var session: ExactNotificationsSession?
  /// Shows reminders in front from the start of the window, also those of an earlier run.
  private var router: ExactNotificationsCenterRouter? = .attach(
    to: UNUserNotificationCenter.current())

  private func session(for call: CallContext) -> ExactNotificationsSession {
    let current =
      session
      ?? ExactNotificationsSession(
        sessionId: call.sessionId, generation: call.generation, allowedSchemes: [], allowedHosts: []
      )
    session = current
    return current
  }

  func scheduleLocal(
    context call: CallContext, args: ExactNotifications_ScheduleLocalArgs
  ) async throws {
    try await session(for: call).scheduleLocal(context: call, args: args)
  }

  func withdraw(_ id: String, _ call: CallContext) throws {
    try session(for: call).cancelLocal(id: id, context: call)
  }

  override func destroy() {
    cancelPush?()
    session?.destroy()
    session = nil
    router?.detach(from: UNUserNotificationCenter.current())
    router = nil
  }
}
