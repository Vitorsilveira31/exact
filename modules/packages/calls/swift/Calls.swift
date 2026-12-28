import CallKit
import ExactAppModules
import ExactModules
import Foundation
import PushKit

final class ExactCallsModule: ExactModule {
  private(set) var receiver: CallReceiver?

  func launch() {
    if receiver == nil { receiver = CallReceiver() }
  }

  func callEvents(context: CallContext) -> AsyncThrowingStream<CallEvent, Error> {
    guard let receiver, let reader = receiver.subscribe() else {
      let reason = "Only one window can read callEvents."
      NSLog("callEvents busy. %@", reason)
      return AsyncThrowingStream(unfolding: { throw ModuleCallError.busy(resource: reason) })
    }
    return AsyncThrowingStream(unfolding: {
      try await receiver.next(reader)
    })
  }

  override func destroy() {
    receiver?.stop()
    receiver = nil
  }
}

@MainActor
final class CallReceiver: NSObject, @preconcurrency PKPushRegistryDelegate,
  @preconcurrency CXProviderDelegate
{
  let registry = PKPushRegistry(queue: .main)
  let provider: CXProvider
  private var live = true
  private var calls = [UUID: CallEvent]()
  private var answered = Set<UUID>()
  private var pending = [CallEvent]()
  private var waiting: CheckedContinuation<Void, Never>?

  override init() {
    let config = CXProviderConfiguration()
    config.supportsVideo = true
    config.maximumCallGroups = 2
    provider = CXProvider(configuration: config)
    super.init()
    provider.setDelegate(self, queue: .main)
    registry.delegate = self
    registry.desiredPushTypes = [.voIP]
  }

  func stop() {
    live = false
    registry.desiredPushTypes = []
    provider.invalidate()
    wake()
  }

  private func wake() {
    waiting?.resume()
    waiting = nil
  }

  final class Reader: Sendable {}
  private weak var owner: Reader?

  func subscribe() -> Reader? {
    guard owner == nil else { return nil }
    let reader = Reader()
    owner = reader
    return reader
  }

  func next(_ reader: Reader) async throws -> CallEvent? {
    guard owner === reader else { throw CancellationError() }
    defer { if Task.isCancelled { owner = nil } }
    while pending.isEmpty && live {
      guard waiting == nil else { throw ModuleCallError.busy(resource: "callEvents") }
      try Task.checkCancellation()
      await withTaskCancellationHandler {
        await withCheckedContinuation { waiting = $0 }
      } onCancel: {
        Task { @MainActor in
          if self.owner === reader { self.wake() }
        }
      }
    }
    try Task.checkCancellation()
    return live ? pending.removeFirst() : nil
  }

  // Reserve answer and end when admitting a call. An answered call needs only end.
  private var available: Int {
    32 - pending.count - 2 * calls.count + answered.count
  }

  private func token(_ value: String) {
    guard live else { return }
    if available == 0, let last = pending.lastIndex(where: { $0.kind == "token" }) {
      pending.remove(at: last)
    }
    pending.append(CallEvent(kind: "token", id: "", displayName: "", video: false, token: value))
    wake()
  }

  func pushRegistry(
    _ registry: PKPushRegistry, didUpdate credentials: PKPushCredentials, for type: PKPushType
  ) {
    token(credentials.token.map { String(format: "%02x", $0) }.joined())
  }

  func pushRegistry(_ registry: PKPushRegistry, didInvalidatePushTokenFor type: PKPushType) {
    token("")
  }

  func pushRegistry(
    _ registry: PKPushRegistry, didReceiveIncomingPushWith payload: PKPushPayload,
    for type: PKPushType, completion: @escaping () -> Void
  ) {
    let update = CXCallUpdate()
    let fields = payload.dictionaryPayload["exact-call"] as? [String: Any]
    var uuid = UUID()
    // Leave space for the first token even when calls arrive before registration.
    let slots = pending.contains { $0.kind == "token" } ? 3 : 4
    if live, available >= slots, let id = fields?["id"] as? String, let key = UUID(uuidString: id),
      calls[key] == nil, let name = fields?["displayName"] as? String,
      !name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
      let video = fields?["video"] as? NSNumber, CFGetTypeID(video) == CFBooleanGetTypeID()
    {
      uuid = key
      update.localizedCallerName = name
      update.remoteHandle = CXHandle(type: .generic, value: name)
      update.hasVideo = video.boolValue
      let call = CallEvent(
        kind: "incoming", id: id, displayName: name, video: video.boolValue, token: "")
      calls[key] = call
      pending.append(call)
      wake()
    }
    if calls[uuid] == nil {
      update.remoteHandle = CXHandle(type: .generic, value: "Unknown")
    }
    report(uuid, update, completion)
  }

  private func report(_ id: UUID, _ update: CXCallUpdate, _ completion: @escaping () -> Void) {
    let failed = calls[id] == nil
    let finish: @MainActor @Sendable (Bool) -> Void = { [self] rejected in
      if failed && !rejected {
        provider.reportCall(with: id, endedAt: nil, reason: .failed)
      } else if rejected {
        end(id)
      }
      completion()
    }
    provider.reportNewIncomingCall(with: id, update: update) { error in
      Task { @MainActor in finish(error != nil) }
    }
  }

  private func emit(_ kind: String, _ call: CallEvent) {
    pending.append(
      CallEvent(
        kind: kind, id: call.id, displayName: call.displayName, video: call.video, token: ""))
    wake()
  }

  func provider(_ provider: CXProvider, perform action: CXAnswerCallAction) {
    let id = action.callUUID
    guard live, let call = calls[id], answered.insert(id).inserted else { return action.fail() }
    emit("answer", call)
    action.fulfill()
  }

  func provider(_ provider: CXProvider, perform action: CXEndCallAction) {
    let id = action.callUUID
    guard live, calls[id] != nil else { return action.fail() }
    end(id, declined: !answered.contains(id))
    action.fulfill()
  }

  private func end(_ id: UUID, declined: Bool = false) {
    guard let call = calls.removeValue(forKey: id) else { return }
    answered.remove(id)
    emit(declined ? "decline" : "end", call)
  }

  func providerDidReset(_ provider: CXProvider) {
    for id in calls.keys { end(id) }
  }
}
