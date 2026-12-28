import ExactAppModules
import ExactModules

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

@MainActor struct SystemLanguageModel {
  enum Reason { case deviceNotEligible, appleIntelligenceNotEnabled, modelNotReady }
  enum Availability: Equatable {
    case available
    case unavailable(Reason)
  }
  static var `default` = Self(availability: .available)
  let availability: Availability
}

@MainActor struct LanguageModelSession {
  let model: SystemLanguageModel
  let instructions: String
  struct Snapshot: Sendable { let content: String }
  struct Refused: Error {}

  func streamResponse(to prompt: String) -> AsyncThrowingStream<Snapshot, Error> {
    precondition(instructions == "Briefly")
    return AsyncThrowingStream { output in
      if prompt == "empty" {
        output.yield(.init(content: ""))
        output.finish()
        return
      }
      output.yield(.init(content: "A"))
      switch prompt {
      case "finish":
        output.yield(.init(content: "AB"))
        output.finish()
      case "fail":
        output.finish(throwing: Refused())
      case "wait":
        output.onTermination = { _ in }
      default:
        fatalError("Started a request without a foreground, available model")
      }
    }
  }
}

#if os(macOS)
  final class ForegroundApp: NSApplication {
    override var isActive: Bool { true }
  }

  @main struct Probe {
    @MainActor static func main() async throws {
      _ = ForegroundApp.shared
      let window = NSWindow(
        contentRect: .init(x: 0, y: 0, width: 80, height: 80),
        styleMask: [.titled], backing: .buffered, defer: false)
      window.orderFront(nil)
      defer { window.orderOut(nil) }
      try await Offline.check(
        ExactSDKHost(anchor: window.contentView!), owner: NSApp,
        stops: [NSApplication.willResignActiveNotification, NSApplication.willHideNotification]
      ) { window.orderOut(nil) }
    }
  }
#else
  @MainActor func checkScene(_ view: UIView) async throws {
    try await Offline.check(
      ExactSDKHost(anchor: view), owner: view.window!.windowScene!,
      stops: [UIScene.willDeactivateNotification]
    ) { view.removeFromSuperview() }
  }
#endif

@MainActor private enum Offline {
  static func check(
    _ host: ExactSDKHost, owner: AnyObject, stops: [Notification.Name], hide: () -> Void
  ) async throws {
    let module = ExactLanguageModelModule(context: .init())
    func call(_ id: UInt64) -> CallContext {
      let call = CallContext(
        sessionId: 1, generation: 1, owner: 1, requestId: id,
        origin: .app, userActivation: false, foreground: true)
      host.begin(call) { true }
      host.bind(module.context, call, grants: [])
      return call
    }
    func ask(_ id: UInt64, _ prompt: String) -> AsyncStream<LanguageModelResponse> {
      module.promptStreaming(
        context: call(id), args: .init(instructions: "Briefly", prompt: prompt))
    }
    func last(_ stream: AsyncStream<LanguageModelResponse>) async -> LanguageModelResponse? {
      var result: LanguageModelResponse?
      for await snapshot in stream { result = snapshot }
      return result
    }
    for (failure, reason) in [
      (SystemLanguageModel.Reason.deviceNotEligible, ModelReason.deviceNotEligible),
      (.appleIntelligenceNotEnabled, .notEnabled), (.modelNotReady, .modelNotReady),
    ] {
      SystemLanguageModel.default = .init(availability: .unavailable(failure))
      let status = try await module.availability(context: call(1), args: .init())
      precondition(status == .init(availability: .unavailable, reason: reason, leavesDevice: false))
      let end = await last(ask(2, "blocked"))
      precondition(end?.state == .unavailable)
    }
    SystemLanguageModel.default = .init(availability: .available)
    let status = try await module.availability(context: call(3), args: .init())
    precondition(status == .init(availability: .available, reason: nil, leavesDevice: false))
    let done = await last(ask(4, "finish"))
    precondition(done == .init(state: .complete, text: "AB"))
    let empty = await last(ask(10, "empty"))
    precondition(empty == .init(state: .failed, text: ""))
    let failed = await last(ask(5, "fail"))
    precondition(failed?.state == .failed)
    for (offset, name) in stops.enumerated() {
      let id = UInt64(20 + offset)
      var reader = ask(id, "wait").makeAsyncIterator()
      let first = await reader.next()
      precondition(first == .init(state: .generating, text: "A"))
      let producer = module.requests[id]!
      NotificationCenter.default.post(name: name, object: owner)
      precondition(producer.isCancelled)
      let aborted = await reader.next()
      precondition(aborted?.state == .aborted)
      let end = await reader.next()
      precondition(end == nil)
    }
    let waiting = ask(8, "wait")
    let producer = module.requests[8]!
    let page = Task {
      for await sample in waiting {
        precondition(sample.state == .generating)
        withUnsafeCurrentTask { $0?.cancel() }
      }
    }
    await page.value
    precondition(producer.isCancelled)
    await producer.value
    precondition(module.requests.isEmpty)
    let pending = ask(9, "must never start")
    let task = module.requests[9]!
    module.destroy()
    let retired = await last(pending)
    precondition(retired == nil && task.isCancelled && module.requests.isEmpty)
    hide()
    let hidden = await last(ask(7, "hidden"))
    precondition(hidden?.state == .aborted)
  }
}
