import CoreFoundation
import Foundation

@MainActor class ExactModule { func destroy() {} }
struct CallContext {}
enum ModuleCallError: Error { case busy(resource: String) }
struct CallEvent: Sendable {
  let kind, id, displayName: String
  let video: Bool
  let token: String
}
protocol PKPushRegistryDelegate: AnyObject {}
protocol CXProviderDelegate: AnyObject {}
enum PKPushType { case voIP }
struct PKPushPayload { let dictionaryPayload: [String: Any] }
struct PKPushCredentials { let token: Data }
class PKPushRegistry {
  init(queue: DispatchQueue) {}
  weak var delegate: CallReceiver?
  var desiredPushTypes = Set<PKPushType>()
  @MainActor func send(_ fields: [String: Any], _ done: @escaping () -> Void) {
    delegate!.pushRegistry(
      self, didReceiveIncomingPushWith: PKPushPayload(dictionaryPayload: ["exact-call": fields]),
      for: .voIP, completion: done)
  }
}
class CXProviderConfiguration {
  var supportsVideo = false
  var maximumCallGroups = 1
}
struct CXHandle {
  enum Kind { case generic }
  let type: Kind
  let value: String
}
class CXCallUpdate {
  var localizedCallerName: String?
  var remoteHandle: CXHandle?
  var hasVideo = false
}
class CXProvider {
  enum Reason { case failed }
  init(configuration: CXProviderConfiguration) {}
  func setDelegate(_ receiver: CallReceiver, queue: DispatchQueue) {}
  var reports = [(UUID, CXCallUpdate, (Error?) -> Void)]()
  var ended = [UUID]()
  func reportNewIncomingCall(
    with id: UUID, update: CXCallUpdate, completion: @escaping (Error?) -> Void
  ) {
    reports.append((id, update, completion))
  }
  func reportCall(with id: UUID, endedAt: Date?, reason: Reason) { ended.append(id) }
  func invalidate() {}
}
class CXAnswerCallAction {
  let callUUID: UUID
  init(_ id: UUID) { callUUID = id }
  func fulfill() {}
  func fail() { fatalError() }
}
class CXEndCallAction: CXAnswerCallAction {}

@main struct Probe {
  @MainActor static func expectBusy(_ module: ExactCallsModule) async throws {
    var other = module.callEvents(context: CallContext()).makeAsyncIterator()
    do {
      _ = try await other.next()
      fatalError("A second reader got the stream")
    } catch ModuleCallError.busy(let reason) {
      precondition(reason == "Only one window can read callEvents.")
    }
  }

  @MainActor static func main() async throws {
    let module = ExactCallsModule()
    precondition(module.receiver == nil)
    try await expectBusy(module)
    module.launch()
    let receiver = module.receiver!
    module.launch()
    precondition(module.receiver === receiver)
    let push = receiver.registry
    let kit = receiver.provider
    precondition(push.desiredPushTypes == [.voIP])
    receiver.pushRegistry(push, didUpdate: PKPushCredentials(token: Data([1, 255])), for: .voIP)
    let a = UUID()
    let b = UUID()
    for id in [a, b] {
      push.send(["id": id.uuidString, "displayName": "Caller", "video": true]) {}
    }
    precondition(kit.reports.map { $0.0 } == [a, b])
    precondition(kit.reports.allSatisfy { $0.1.hasVideo && $0.1.localizedCallerName == "Caller" })
    for report in kit.reports.reversed() { report.2(nil) }
    receiver.provider(kit, perform: CXAnswerCallAction(a))
    receiver.provider(kit, perform: CXEndCallAction(b))
    receiver.provider(kit, perform: CXEndCallAction(a))
    var stream = module.callEvents(context: CallContext()).makeAsyncIterator()
    let token = try await stream.next()
    precondition(token?.token == "01ff")
    try await expectBusy(module)
    for (kind, id) in [("incoming", a), ("incoming", b), ("answer", a), ("decline", b), ("end", a)]
    {
      let event = try await stream.next()
      precondition(event?.kind == kind && event?.id == id.uuidString)
    }
    func report(_ fields: [String: Any], rejected: Bool = false) async {
      let count = kit.reports.count
      await withCheckedContinuation { done in
        push.send(fields) { done.resume() }
        precondition(kit.reports.count == count + 1)
        kit.reports[count].2(rejected ? CancellationError() : nil)
      }
    }
    func failed(_ fields: [String: Any]) async {
      let count = kit.ended.count
      await report(fields)
      precondition(kit.ended.count == count + 1 && kit.ended.last == kit.reports.last!.0)
    }
    let id = a.uuidString.lowercased()
    let valid: [String: Any] = ["id": id, "displayName": "Caller", "video": false]
    for (key, value): (String, Any) in [("id", "wrong"), ("displayName", "  "), ("video", 1)] {
      var invalid = valid
      invalid[key] = value
      await failed(invalid)
    }
    await failed([:])
    await report(valid, rejected: true)
    await report(valid)
    await failed(valid)
    precondition(kit.ended.last != a)
    receiver.providerDidReset(kit)
    receiver.pushRegistry(push, didInvalidatePushTokenFor: .voIP)
    for kind in ["incoming", "end", "incoming", "end"] {
      let event = try await stream.next()
      precondition(event?.id == id && event?.kind == kind)
    }

    let revoked = try await stream.next()
    precondition(revoked?.kind == "token" && revoked?.token == "")
    module.destroy()
    await failed(valid)
    let final = try await stream.next()
    precondition(final == nil && push.desiredPushTypes.isEmpty)
    try await checkCapacityAndCancellation()
  }

  @MainActor static func checkCapacityAndCancellation() async throws {
    let module = ExactCallsModule()
    module.launch()
    let receiver = module.receiver!
    let push = receiver.registry
    let kit = receiver.provider
    receiver.pushRegistry(push, didInvalidatePushTokenFor: .voIP)
    let (ready, signal) = AsyncStream<Void>.makeStream()
    let subscription = module.callEvents(context: CallContext())
    let reader = Task { @MainActor in
      var stream = subscription.makeAsyncIterator()
      let token = try await stream.next()
      precondition(token?.kind == "token")
      signal.finish()
      return try await stream.next()
    }
    for await _ in ready {}
    reader.cancel()
    let a = UUID()
    push.send(["id": a.uuidString, "displayName": "Caller", "video": false]) {}
    _ = await reader.result
    kit.reports[0].2(nil)
    for i in 0..<30 {
      receiver.pushRegistry(push, didUpdate: PKPushCredentials(token: Data([UInt8(i)])), for: .voIP)
    }
    await withCheckedContinuation { done in
      push.send(["id": UUID().uuidString, "displayName": "Other", "video": true]) { done.resume() }
      precondition(kit.reports.count == 2)
      kit.reports[1].2(nil)
    }
    precondition(kit.ended == [kit.reports[1].0])
    receiver.provider(kit, perform: CXAnswerCallAction(a))
    receiver.provider(kit, perform: CXEndCallAction(a))
    var stream = module.callEvents(context: CallContext()).makeAsyncIterator()
    withExtendedLifetime(subscription) {}
    let first = try await stream.next()
    precondition(first?.id == a.uuidString)
    for i in Array(0..<28) + [29] {
      let event = try await stream.next()
      precondition(event?.token == String(format: "%02x", i))
    }
    for kind in ["answer", "end"] {
      let event = try await stream.next()
      precondition(event?.kind == kind && event?.id == a.uuidString)
    }
  }
}
