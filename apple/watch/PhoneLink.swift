// Both ends of watch.sync share the same snapshot format (LLP 1172.016 E4).
import Foundation

struct WatchSnapshot {
  let install: String
  let retired: Set<String>
  let revision: Int
  let states: [String: String]

  static func revision(_ context: [String: Any]) -> Int {
    if let revision = context["revision"] as? Int { return revision }
    // A phone built before numbered snapshots sent only the date.
    guard let date = context["sent"] as? Date else { return 0 }
    return Int(date.timeIntervalSince1970 * 1_000_000)
  }

  var inbox: [String: Any] {
    [
      "format": 1, "install": install, "retired": Array(retired), "revision": revision,
      "state": states,
    ]
  }

  static func read(_ context: [String: Any], names: Set<String>, after last: Self? = nil) -> Self? {
    let next = revision(context)
    let install = context["install"] as? String ?? ""
    guard context["format"] as? Int == 1, next > 0,
      let values = context["state"] as? [String: String]
    else { return nil }
    var retired = last?.retired ?? Set(context["retired"] as? [String] ?? [])
    if let last {
      if install == last.install {
        guard next > last.revision else { return nil }
      } else {
        guard !install.isEmpty, !retired.contains(install) else { return nil }
        retired.insert(last.install)
      }
    }
    // A change of names can empty the inbox without resetting its revision.
    let states = values.filter { names.contains($0.key) && !$0.value.contains("\0") }
    return Self(install: install, retired: retired, revision: next, states: states)
  }

  static func make(_ states: [String: String], install: String, after last: Int, now: Date) throws
    -> [String: Any]
  {
    let context: [String: Any] = [
      "format": 1, "install": install, "revision": last + 1, "state": states, "sent": now,
    ]
    let size = try PropertyListSerialization.data(
      fromPropertyList: context, format: .binary, options: 0
    ).count
    guard size <= 65_536 else { throw TooLarge(bytes: size) }
    return context
  }

  struct TooLarge: Error {
    let bytes: Int
  }
}

struct WatchSender {
  private var sent: [String: Data] = [:]
  private var oversized = false

  mutating func reactivate() {
    if !oversized { sent = [:] }
  }

  mutating func send(
    _ states: [String: String], install: String, previous: @autoclosure () -> [String: Any],
    update: ([String: Any]) throws -> Void
  ) throws {
    let saved = states.mapValues { Data($0.utf8) }
    guard saved != sent else { return }
    oversized = false
    sent = [:]
    guard !saved.isEmpty else { return }
    let previous = previous()
    let last = previous["install"] as? String == install ? WatchSnapshot.revision(previous) : 0
    do {
      try update(WatchSnapshot.make(states, install: install, after: last, now: Date()))
      sent = saved
    } catch let error as WatchSnapshot.TooLarge {
      sent = saved
      oversized = true
      throw error
    }
  }
}

#if os(iOS) || os(watchOS)
  import WatchConnectivity

  @MainActor final class PhoneLink: NSObject, WCSessionDelegate {
    private let keys: [String: String]
    private let names: Set<String>
    private var sender = WatchSender()
    private let install: String
    private let inbox: String
    private var latest: WatchSnapshot?
    var receive: (([String: String]) -> Void)? {
      didSet {
        if let latest, !latest.states.isEmpty { receive?(latest.states) }
      }
    }

    init(app: String, send: [String], receive: [String]) {
      let prefix = app == Bundle.main.bundleIdentifier ? "exact." : "exact.app.\(app)."
      inbox = prefix + "watch.received"
      let key = prefix + "watch.install"
      install = UserDefaults.standard.string(forKey: key) ?? UUID().uuidString
      UserDefaults.standard.set(install, forKey: key)
      keys = Dictionary(uniqueKeysWithValues: send.map { ($0, "\(prefix)state.\($0)") })
      names = Set(receive)
      super.init()
      latest = WatchSnapshot.read(
        UserDefaults.standard.dictionary(forKey: inbox) ?? [:], names: names)
      guard WCSession.isSupported() else { return }
      WCSession.default.delegate = self
      WCSession.default.activate()
    }

    func send() {
      guard !keys.isEmpty, WCSession.isSupported() else { return }
      let session = WCSession.default
      guard session.activationState == .activated else { return }
      #if os(iOS)
        guard session.isWatchAppInstalled else { return }
      #endif
      var states: [String: String] = [:]
      for (name, key) in keys { states[name] = UserDefaults.standard.string(forKey: key) }
      do {
        try sender.send(
          states, install: install, previous: session.applicationContext,
          update: session.updateApplicationContext)
      } catch let error as WatchSnapshot.TooLarge {
        NSLog("watch.sync holds %d bytes, over 65536. Shorten a state.", error.bytes)
      } catch {
        NSLog("watch.sync was not sent: %@", String(describing: error))
      }
    }

    private func read(_ context: [String: Any]) {
      guard !names.isEmpty, let next = WatchSnapshot.read(context, names: names, after: latest)
      else { return }
      // Keep the revision and its values together. Replay them on open if the app stopped
      // between receiving the context and committing the turn.
      UserDefaults.standard.set(next.inbox, forKey: inbox)
      latest = next
      if !next.states.isEmpty { receive?(next.states) }
    }

    nonisolated func session(
      _ session: WCSession, activationDidCompleteWith state: WCSessionActivationState, error: Error?
    ) {
      guard state == .activated else { return }
      DispatchQueue.main.async {
        self.read(WCSession.default.receivedApplicationContext)
        self.sender.reactivate()
        self.send()
      }
    }

    nonisolated func session(
      _ session: WCSession, didReceiveApplicationContext context: [String: Any]
    ) {
      DispatchQueue.main.async { self.read(context) }
    }

    #if os(iOS)
      nonisolated func sessionWatchStateDidChange(_ session: WCSession) {
        DispatchQueue.main.async {
          self.sender.reactivate()
          self.send()
        }
      }
      nonisolated func sessionDidBecomeInactive(_ session: WCSession) {}
      nonisolated func sessionDidDeactivate(_ session: WCSession) { session.activate() }
    #endif
  }
#endif
