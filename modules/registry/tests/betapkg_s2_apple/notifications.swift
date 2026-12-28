import ExactModules
import Foundation
import UserNotifications

/// A notification center that records requests and removals. While `holdAdds` is set, each
/// `add` waits until `releaseAdds()`.
final class Center: ExactNotificationCenter, @unchecked Sendable {
  let lock = NSLock()
  weak var delegate: (any UNUserNotificationCenterDelegate)?
  var pending: [String: UNNotificationRequest] = [:]
  var removed: [String] = []
  var cleared: [String] = []
  var holdAdds = false
  var addsEntered = 0
  var held: [CheckedContinuation<Void, Never>] = []

  /// Runs while the person reads the question.
  var whileAsking: (@MainActor @Sendable () async throws -> Void)?
  var permitted = true

  func requestAuthorization(options: UNAuthorizationOptions) async throws -> Bool {
    try await lock.withLock { whileAsking }?()
    return lock.withLock { permitted }
  }

  func add(_ request: UNNotificationRequest) async throws {
    let hold = lock.withLock {
      addsEntered += 1
      return holdAdds
    }
    if hold {
      await withCheckedContinuation { waiter in lock.withLock { held.append(waiter) } }
    }
    lock.withLock { pending[request.identifier] = request }
  }

  func releaseAdds() {
    let waiters = lock.withLock {
      holdAdds = false
      defer { held.removeAll() }
      return held
    }
    for waiter in waiters { waiter.resume() }
  }

  func removePendingNotificationRequests(withIdentifiers identifiers: [String]) {
    lock.withLock {
      for id in identifiers { pending[id] = nil }
      removed += identifiers
    }
  }

  func removeDeliveredNotifications(withIdentifiers identifiers: [String]) {
    lock.withLock { cleared += identifiers }
  }

  func next(_ id: String) -> Date? {
    let trigger = lock.withLock { pending[id]?.trigger }
    return (trigger as? UNCalendarNotificationTrigger)?.nextTriggerDate()
  }

  var pendingIds: Set<String> { lock.withLock { Set(pending.keys) } }
}

final class Taps: @unchecked Sendable {
  let lock = NSLock()
  var taps: [ExactNotificationTap] = []
  func add(_ tap: ExactNotificationTap) { lock.withLock { taps.append(tap) } }
  var all: [ExactNotificationTap] { lock.withLock { taps } }
}

final class PriorDelegate: NSObject, UNUserNotificationCenterDelegate {}

final class Flag: @unchecked Sendable {
  let lock = NSLock()
  var value = false
  func set() { lock.withLock { value = true } }
  var isSet: Bool { lock.withLock { value } }
}

func refused(_ raw: String) -> Bool {
  (try? exactValidateNotificationTapUrl(
    raw, allowedSchemes: ["https"], allowedHosts: ["example.com"])) == nil
}

@MainActor
func waitUntil(_ condition: () -> Bool) async -> Bool {
  for _ in 0..<200 {
    if condition() { return true }
    try? await Task.sleep(nanoseconds: 10_000_000)
  }
  return condition()
}

@MainActor
func open(_ id: UInt64, _ center: Center) -> ExactNotificationsSession {
  ExactNotificationsSession(
    sessionId: id, generation: 1, allowedSchemes: [], allowedHosts: [], center: center)
}

/// Reminders with a time belong to the app, whichever window sets, changes or cancels them.
@MainActor
func lasting(_ checks: Checks) async {
  func schedule(
    _ session: ExactNotificationsSession, _ number: UInt64, at: Double? = nil, daily: String? = nil,
    asks: Bool? = nil
  ) async throws {
    try await session.scheduleLocal(
      context: context(session: number, gesture: asks == true),
      args: ExactNotifications_ScheduleLocalArgs(
        id: "fast", title: "t", requestPermission: asks, at: at, daily: daily))
  }
  let center = Center()
  func dailyOnly(_ hour: Int, _ minute: Int) -> Bool {
    let trigger = center.lock.withLock {
      center.pending["exact.app.fast"]?.trigger as? UNCalendarNotificationTrigger
    }
    return center.pendingIds == ["exact.app.fast"] && trigger?.repeats == true
      && trigger?.dateComponents == DateComponents(hour: hour, minute: minute)
  }

  let prior = PriorDelegate()
  center.delegate = prior
  let a = open(1, center)
  let soon = (Date().timeIntervalSince1970 + 16 * 3600).rounded(.down)
  try? await schedule(a, 1, at: soon * 1000 + 250)
  checks.that(
    center.next("exact.app.fast") == Date(timeIntervalSince1970: soon + 1),
    "a reminder at a set time shows at \(String(describing: center.next("exact.app.fast")))")
  await a.destroy().value
  checks.that(center.delegate === prior, "a window without a tap handler kept the delegate")
  checks.that(
    center.pendingIds == ["exact.app.fast"], "a reminder with a time left with its session")

  let b = open(2, center)
  try? await schedule(b, 2, daily: "08:30")
  checks.that(dailyOnly(8, 30), "the daily reminder did not repeat at 08:30")
  try? await schedule(b, 2)
  checks.that(
    center.pendingIds == ["exact.2.1.fast"], "a reminder without a time left the one with a time")
  try? await schedule(b, 2, at: soon * 1000)
  checks.that(
    center.pendingIds == ["exact.app.fast"], "a reminder with a time left the one without")

  let c = open(3, center)
  try? c.cancelLocal(id: "fast", context: context(session: 3))
  checks.that(
    center.pendingIds.isEmpty && center.cleared.contains("exact.app.fast"),
    "another window could not cancel the reminder")

  // A session that ends while the center takes the request does not take the reminder along. A
  // cancellation does.
  for canceller: UInt64? in [nil, 4, 3] {
    let session = open(4, center)
    center.holdAdds = true
    let posting = Task { try? await schedule(session, 4, at: soon * 1000) }
    checks.that(
      await waitUntil { center.lock.withLock { !center.held.isEmpty } },
      "the center never received the timed reminder")
    if let canceller {
      let window = canceller == 4 ? session : c
      try? window.cancelLocal(id: "fast", context: context(session: canceller))
    }
    let ending = session.destroy()
    center.releaseAdds()
    await posting.value
    await ending.value
    checks.that(
      center.pendingIds == (canceller == nil ? ["exact.app.fast"] : []),
      "the center kept \(center.pendingIds) after cancellation by \(String(describing: canceller))")
  }

  // `cancelLocal` also ends a call whose question is still open, before it shows anything.
  let asking = open(6, center)
  center.whileAsking = { try asking.cancelLocal(id: "fast", context: context(session: 6)) }
  let entered = center.lock.withLock { center.addsEntered }
  try? await schedule(asking, 6, at: soon * 1000, asks: true)
  checks.that(
    center.pendingIds.isEmpty && center.lock.withLock { center.addsEntered } == entered,
    "a reminder came back after the question")
  center.whileAsking = nil
  try? await schedule(asking, 6, at: soon * 1000, asks: true)
  checks.that(
    center.pendingIds == ["exact.app.fast"], "a reminder was lost after the question")

  func superseded() async -> Bool {
    do {
      try await schedule(asking, 6, daily: "08:30", asks: true)
      return false
    } catch {
      return error as? ModuleCallError == .cancelled(requestId: 1)
    }
  }

  let beforePrompt = center.lock.withLock { center.addsEntered }
  center.whileAsking = { try c.cancelLocal(id: "fast", context: context(session: 3)) }
  checks.that(
    await superseded() && center.pendingIds.isEmpty
      && center.lock.withLock { center.addsEntered } == beforePrompt,
    "another window cancelled but the prompt added \(center.pendingIds)")
  center.whileAsking = { try await schedule(c, 3, daily: "09:00") }
  checks.that(
    await superseded() && dailyOnly(9, 0)
      && center.lock.withLock { center.addsEntered } == beforePrompt + 1,
    "the prompt overwrote the other window's time")

  // A refused replacement leaves the first window free to finish.
  center.whileAsking = {
    center.whileAsking = nil
    center.permitted = false
    defer { center.permitted = true }
    do {
      try await schedule(c, 3, daily: "09:00", asks: true)
      checks.that(false, "a denied replacement posted")
    } catch ModuleCallError.permissionDenied {}
  }
  try? await schedule(asking, 6, daily: "08:30", asks: true)
  checks.that(dailyOnly(8, 30), "a refused replacement displaced the first reminder")

  // Keep the first add at the center until the second is waiting for it.
  for close in [false, true] {
    let window = open(9, center)
    center.holdAdds = true
    let earlier = Task { try await schedule(asking, 6, daily: "08:30") }
    checks.that(
      await waitUntil { center.lock.withLock { center.held.count == 1 } },
      "the center never received the earlier add")
    let later = Task { try await schedule(window, 9, daily: "09:00") }
    let router = center.delegate as? ExactNotificationsCenterRouter
    let queued = await waitUntil {
      router?.hasWaitingPost(for: "exact.app.fast") == true
        || center.lock.withLock { center.held.count > 1 }
    }
    checks.that(
      queued && center.lock.withLock { center.held.count == 1 },
      "the replacement did not wait for the first add")
    let ending = close ? window.destroy() : nil
    center.releaseAdds()
    checks.that((try? await earlier.value) != nil, "the queued call cancelled the first add")
    do {
      try await later.value
      checks.that(!close && dailyOnly(9, 0), "a late add displaced its replacement")
    } catch ModuleCallError.cancelled where close {
      checks.that(dailyOnly(8, 30), "closing the queued window lost the first reminder")
    } catch {
      checks.that(false, "a replacement failed with \(error)")
    }
    await (ending ?? window.destroy()).value
  }

  // A reminder without a time still belongs to the window that asked.
  center.whileAsking = { try await schedule(c, 3, daily: "09:00") }
  try? await schedule(asking, 6, asks: true)
  checks.that(
    center.pendingIds == ["exact.6.1.fast", "exact.app.fast"],
    "the untimed and timed reminders did not both survive")
  center.whileAsking = nil
  await asking.destroy().value

  let d = open(5, center)
  try? await schedule(d, 5, at: 1000)
  let request = center.lock.withLock { center.pending["exact.app.fast"] }
  checks.that(request != nil && request?.trigger == nil, "a time in the past waits")
  try? await schedule(d, 5, at: (Date().timeIntervalSince1970 + 30) * 1000)
  let interval = center.lock.withLock {
    center.pending["exact.app.fast"]?.trigger as? UNTimeIntervalNotificationTrigger
  }
  checks.that(
    interval.map { (25...30).contains($0.timeInterval) } == true,
    "a time in half a minute waits \(String(describing: interval))")
  let before = center.lock.withLock { center.addsEntered }
  for (at, daily): (Double?, String?) in [
    (soon, "08:30"), (.nan, nil), (nil, "8:30"), (nil, "24:00"), (nil, "08:60"), (nil, "+8:30"),
  ] {
    do {
      try await schedule(d, 5, at: at, daily: daily)
    } catch ModuleCallError.invalidArgument { continue } catch {}
    checks.that(false, "a wrong time was accepted: \(String(describing: (at, daily)))")
  }
  checks.that(
    center.lock.withLock { center.addsEntered } == before, "a wrong time reached the center")

  await b.destroy().value
  await c.destroy().value
  await d.destroy().value

  // Without a delegate the system shows nothing in front. A window joins before any call.
  let router = ExactNotificationsCenterRouter.attach(to: center)
  checks.that(
    center.delegate === router
      && router.presentation(of: "exact.app.fast")?.contains(.banner) == true
      && router.presentation(of: "push") == nil,
    "a reminder of the app does not show in front")
  router.detach(from: center)
  checks.that(center.delegate === prior, "the last window kept the delegate")
}

@main
struct Probe {
  @MainActor
  static func main() async {
    let checks = Checks()

    // Tap URLs: only allowed schemes and hosts, no credentials, no traversal.
    checks.that(!refused("https://example.com/item/1"), "an allowed tap URL was refused")
    checks.that(refused("javascript:alert(1)"), "a javascript: tap URL was accepted")
    checks.that(refused("https://evil.test/x"), "a tap URL outside the host allowlist was accepted")
    checks.that(refused("https://user:pw@example.com/"), "a tap URL with credentials was accepted")
    checks.that(refused("https://example.com/a/../b"), "a tap URL with traversal was accepted")
    checks.that(
      refused("http://example.com/"), "a tap URL outside the scheme allowlist was accepted")

    // Two sessions on one center: each schedules under its own scoped identifier.
    let center = Center()
    let tapsA = Taps()
    let tapsB = Taps()
    let a = ExactNotificationsSession(
      sessionId: 7, generation: 1, allowedSchemes: ["https"], allowedHosts: ["example.com"],
      center: center, onTap: { tapsA.add($0) })
    let b = ExactNotificationsSession(
      sessionId: 8, generation: 1, allowedSchemes: ["https"], allowedHosts: ["example.com"],
      center: center, onTap: { tapsB.add($0) })
    let reminder = ExactLocalReminder(
      id: "r1", title: "t", body: "b", tapUrl: "https://example.com/item/1")
    try? await a.scheduleLocal(reminder, context: context(session: 7))
    try? await b.scheduleLocal(reminder, context: context(session: 8))
    checks.that(
      center.pendingIds == ["exact.7.1.r1", "exact.8.1.r1"],
      "requests were not scoped to their sessions: \(center.pendingIds)")
    var bad: Error?
    do {
      try await a.scheduleLocal(
        ExactLocalReminder(id: "r2", title: "t", body: "b", tapUrl: "https://evil.test/"),
        context: context(session: 7))
    } catch { bad = error }
    checks.that(
      bad != nil && !center.pendingIds.contains("exact.7.1.r2"),
      "a reminder with a foreign tap URL was posted")
    var stale: Error?
    do {
      try await a.scheduleLocal(reminder, context: context(session: 8))
    } catch { stale = error }
    checks.that(
      stale as? ModuleCallError == .staleLease(leaseId: 1),
      "a call from another session's context was accepted")

    // A tap reaches only the session whose identifier it carries; a foreign URL arrives empty.
    guard let router = center.delegate as? ExactNotificationsCenterRouter else {
      checks.that(false, "no router was installed")
      checks.finish()
    }
    _ = router.deliverTap(
      identifier: a.scopedIdentifier(for: "r1"), actionId: "open",
      userInfo: ["exact.tapUrl": "https://example.com/item/1"])
    checks.that(
      tapsA.all.map(\.notificationId) == ["r1"] && tapsB.all.isEmpty,
      "a tap for one session reached another: A \(tapsA.all), B \(tapsB.all)")
    _ = router.deliverTap(
      identifier: b.scopedIdentifier(for: "r1"), actionId: "open",
      userInfo: ["exact.tapUrl": "https://evil.test/"])
    checks.that(
      tapsB.all.count == 1 && tapsB.all[0].tapUrl == nil,
      "a tap carrying a foreign URL delivered it: \(tapsB.all)")

    // Destroying A removes only A's requests and stops only A's taps.
    await a.destroy().value
    checks.that(
      center.pendingIds == ["exact.8.1.r1"], "destroy removed another session's requests")
    checks.that(
      !router.deliverTap(identifier: a.scopedIdentifier(for: "r1"), actionId: "x", userInfo: [:])
        && router.deliverTap(
          identifier: b.scopedIdentifier(for: "r1"), actionId: "x", userInfo: [:]),
      "destroy changed another session's taps")

    // A post that passed its check before destroy is swept before destroy returns.
    center.holdAdds = true
    let posting = Task { try? await b.scheduleLocal(reminder, context: context(session: 8)) }
    checks.that(
      await waitUntil { center.lock.withLock { !center.held.isEmpty } },
      "the held post never reached the center")
    let returned = Flag()
    let destroying = Task { @MainActor in
      await b.destroy().value
      returned.set()
    }
    try? await Task.sleep(nanoseconds: 200_000_000)
    checks.that(!returned.isSet, "destroy() returned while a checked post was still to come")
    center.releaseAdds()
    await destroying.value
    await posting.value
    checks.that(center.pendingIds.isEmpty, "a post that passed its check outlived destroy")
    checks.that(center.delegate == nil, "the router outlived its last session")

    // After destroy a post is refused before it reaches the center.
    let before = center.lock.withLock { center.addsEntered }
    var late: Error?
    do { try await b.scheduleLocal(reminder, context: context(session: 8)) } catch { late = error }
    checks.that(
      late != nil && center.lock.withLock { center.addsEntered } == before,
      "a destroyed session posted a reminder")
    await lasting(checks)
    checks.finish()
  }
}
