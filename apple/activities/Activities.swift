import ActivityKit
import ObjectiveC
import UIKit

extension ExactActivityAttributes: ActivityAttributes {}

/// Tell the session what ActivityKit knows before it opens, then each change.
@MainActor func followActivities(_ view: SessionView) {
  guard #available(iOS 17.0, *) else { return }
  let live = LiveActivities(view)
  objc_setAssociatedObject(view, LiveActivities.key, live, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  live.publish()
}

@MainActor func closeActivities(_ view: SessionView) {
  guard #available(iOS 17.0, *),
    let live = objc_getAssociatedObject(view, LiveActivities.key) as? LiveActivities
  else { return }
  live.dispose()
  objc_setAssociatedObject(view, LiveActivities.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

/// Runs after each turn: give ActivityKit the sends of the turn.
@MainActor func sendActivities(_ view: SessionView) {
  guard let session = view.session else { return }
  var (bytes, count) = (nil as UnsafePointer<UInt8>?, 0)
  guard exact_session_activity_sends(session, &bytes, &count) else { return }
  let sends = Data(bytes: bytes!, count: count)
  let rows = try! JSONDecoder().decode([[ActivityJSON]].self, from: sends)
  if #available(iOS 17.0, *),
    let live = objc_getAssociatedObject(view, LiveActivities.key) as? LiveActivities
  {
    live.send(rows)
  } else {
    for row in rows { answerActivity(view, row[0], .failure(.init(code: "unsupported"))) }
  }
}

private struct ActivityRefusal: Error { let code: String }

/// The answer runs after the turn that sent, so that it can start the next one.
@MainActor private func answerActivity(
  _ view: SessionView?, _ ticket: ActivityJSON, _ answer: Result<String, ActivityRefusal>
) {
  Task { @MainActor [weak view] in
    guard let view, let session = view.session, let ticket = ticket.text.flatMap(UInt64.init)
    else { return }
    let (done, text) =
      switch answer {
      case .success(let id): (true, Array(id.utf8))
      case .failure(let refusal): (false, Array(refusal.code.utf8))
      }
    if exact_session_activity_answer(session, ticket, done, text, text.count) { view.take() }
  }
}

extension ActivityJSON {
  fileprivate var text: String? { if case .string(let text) = self { text } else { nil } }

  /// Unix milliseconds.
  fileprivate var date: Date? {
    if case .number(let ms) = self { Date(timeIntervalSince1970: ms / 1000) } else { nil }
  }
}

@available(iOS 17.0, *)
extension ActivityState {
  fileprivate var finished: Bool { self == .ended || self == .dismissed }
}

@available(iOS 17.0, *)
@MainActor private final class LiveActivities {
  private typealias Live = Activity<ExactActivityAttributes>
  static let key = unsafeBitCast(LiveActivities.self, to: UnsafeRawPointer.self)
  private weak var view: SessionView?
  private let entries = declared(activityEntries)
  private let pushed = Set(declared(pushStartEntries).map(\.kind))
  private let permission = ActivityAuthorizationInfo()
  private var token: Data?
  private var tokens: [String: Data] = [:]
  private var following: [Task<Void, Never>] = []
  private var followed: [String: [Task<Void, Never>]] = [:]
  private var pending: [[ActivityJSON]] = []
  private var sending: Task<Void, Never>?

  init(_ view: SessionView) {
    self.view = view
    if #available(iOS 17.2, *) { token = Live.pushToStartToken }
    for activity in Live.activities { follow(activity) }
    let (changes, frequent) = (
      permission.activityEnablementUpdates, permission.frequentPushEnablementUpdates
    )
    following += [
      Task { [weak self] in
        for await activity in Live.activityUpdates {
          self?.follow(activity)
          self?.publish()
        }
      },
      Task { [weak self] in
        for await _ in changes { self?.publish() }
      },
      Task { [weak self] in
        for await _ in frequent { self?.publish() }
      },
    ]
    if #available(iOS 17.2, *) {
      following.append(
        Task { [weak self] in
          for await token in Live.pushToStartTokenUpdates {
            self?.token = token
            self?.publish()
          }
        })
    }
  }

  private static func declared(_ list: String) -> [ExactActivityAttributes] {
    try! JSONDecoder().decode([ExactActivityAttributes].self, from: Data(list.utf8))
  }

  func dispose() {
    view = nil
    sending?.cancel()
    pending.removeAll()
    for task in following { task.cancel() }
    for tasks in followed.values { for task in tasks { task.cancel() } }
    followed.removeAll()
    tokens.removeAll()
  }

  private func follow(_ activity: Live) {
    guard view != nil, followed[activity.id] == nil, !activity.activityState.finished else {
      return
    }
    followed[activity.id] = [
      Task { [weak self] in
        for await state in activity.activityStateUpdates {
          self?.publish()
          if state.finished { break }
        }
        self?.tokens.removeValue(forKey: activity.id)
        let tasks = self?.followed.removeValue(forKey: activity.id)
        for task in tasks ?? [] { task.cancel() }
      },
      Task { [weak self] in
        for await _ in activity.contentUpdates { self?.publish() }
      },
    ]
    if pushed.contains(activity.attributes.kind) {
      followed[activity.id]?.append(
        Task { [weak self] in
          for await token in activity.pushTokenUpdates {
            guard !Task.isCancelled else { return }
            self?.tokens[activity.id] = token
            self?.publish()
          }
        })
    }
  }

  private struct Row: Encodable {
    let id, kind, state, activityState: String
    let token: ActivityJSON
  }

  private func row(_ activity: Live) -> Row? {
    let status = activity.activityState
    let state =
      switch status {
      case .active: "active"
      case .stale: "stale"
      case .ended: "ended"
      case .dismissed: "dismissed"
      default: "pending"
      }
    guard let content = try? JSONEncoder().encode(activity.content.state.state) else { return nil }
    let token: Data? =
      if !status.finished, pushed.contains(activity.attributes.kind) {
        tokens[activity.id] ?? activity.pushToken
      } else {
        nil
      }
    return Row(
      id: activity.id, kind: activity.attributes.kind,
      state: String(decoding: content, as: UTF8.self),
      activityState: state, token: token.map { .string(hex($0)) } ?? .null)
  }

  private func hex(_ token: Data) -> String {
    token.map { String(format: "%02x", $0) }.joined()
  }

  func publish() {
    guard let view, let session = view.session else { return }
    let rows = try? JSONEncoder().encode(Live.activities.compactMap(row))
    // A token from before the person turned Live Activities off starts nothing.
    let token = permission.areActivitiesEnabled ? token : nil
    let startToken = token.map(hex)
    let text = """
      {"activities":\(String(decoding: rows ?? Data("[]".utf8), as: UTF8.self)),\
      "frequentPushesEnabled":\(permission.frequentPushesEnabled),\
      "pushToStartActivities":\(pushStartEntries),\
      "pushToStartToken":\(startToken.map { "\"\($0)\"" } ?? "null")}
      """
    var facts = Array(text.utf8)
    switch exact_session_activities(session, &facts, facts.count) {
    case 0: break
    case 1: view.take()
    default: view.refuse(view.sessionError())
    }
  }

  /// One send at a time: an end waits for the update before it.
  func send(_ rows: [[ActivityJSON]]) {
    pending.append(contentsOf: rows)
    guard sending == nil else { return }
    sending = Task { [weak self] in
      guard let self else { return }
      defer { sending = nil }
      while !Task.isCancelled && !pending.isEmpty {
        let rows = pending
        pending.removeAll()
        for row in rows {
          let result = await perform(row)
          guard !Task.isCancelled else { return }
          answerActivity(view, row[0], result)
        }
      }
    }
  }

  private func perform(_ row: [ActivityJSON]) async -> Result<String, ActivityRefusal> {
    guard row.count >= 5 else { return .failure(.init(code: "encoding")) }
    let name = row[1].text
    // An update may leave out its alert and its stale date.
    let args = Array(row[3...]) + [.null, .null]
    let id = args[0].text
    let starting = name == "startActivity"
    let live = starting ? nil : Live.activities.first { $0.id == id }
    let kind = starting ? id : live?.attributes.kind
    guard let entry = entries.first(where: { $0.kind == kind }) else {
      return .failure(.init(code: "unknown"))
    }
    guard row[2].text == activityStateTypes[entry.kind] else {
      return .failure(.init(code: "encoding"))
    }
    let state = ExactActivityAttributes.ContentState(shape: entry.shape, state: args[1])
    let stale = name == "updateActivity" ? args[3].date : nil
    let content = ActivityContent(state: state, staleDate: stale)
    let encoder = JSONEncoder()
    guard let attributes = try? encoder.encode(live?.attributes ?? entry),
      let encoded = try? encoder.encode(state)
    else { return .failure(.init(code: "encoding")) }
    guard attributes.count + encoded.count <= 4096 else {
      return .failure(.init(code: "size"))
    }
    guard let live else { return start(entry, content) }
    if name == "endActivity" {
      let dismissal: ActivityUIDismissalPolicy =
        args[2].date.map { .after($0) } ?? (args[2].text == "immediate" ? .immediate : .default)
      await live.end(content, dismissalPolicy: dismissal)
    } else {
      let alert = args[2].text.map {
        AlertConfiguration(title: "\($0)", body: "", sound: .default)
      }
      await live.update(content, alertConfiguration: alert)
    }
    publish()
    return .success(live.id)
  }

  private func start(
    _ entry: ExactActivityAttributes, _ content: ActivityContent<Live.ContentState>
  ) -> Result<String, ActivityRefusal> {
    do {
      let pushType: PushType? = pushed.contains(entry.kind) ? .token : nil
      let live = try Live.request(attributes: entry, content: content, pushType: pushType)
      follow(live)
      publish()
      return .success(live.id)
    } catch {
      let code =
        switch error as? ActivityAuthorizationError {
        case .denied: "denied"
        case .visibility: "visibility"
        case .globalMaximumExceeded, .targetMaximumExceeded: "limit"
        case .attributesTooLarge: "size"
        case .unsupported, .unsupportedTarget: "unsupported"
        default: "refused"
        }
      NSLog("The activity %@ did not start: %@", entry.kind, String(describing: error))
      return .failure(.init(code: code))
    }
  }
}
