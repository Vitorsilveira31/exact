import ExactAppModules
import ExactModules
import FoundationModels

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

extension ExactLanguageModelModule {
  func promptStreaming(
    context call: CallContext, args: ExactLanguageModel_PromptStreamingStreamInput
  )
    -> AsyncStream<LanguageModelResponse>
  {
    let (stream, output) = AsyncStream<LanguageModelResponse>.makeStream(
      bufferingPolicy: .bufferingNewest(1))
    let id = call.requestId
    let task = Task { @MainActor [weak self] in
      defer {
        self?.requests[id] = nil
        output.finish()
      }
      guard let self, !Task.isCancelled else { return }
      let lifetime = ForegroundRequest()
      guard call.foreground, lifetime.observe(context, call) else {
        output.yield(.init(state: .aborted, text: ""))
        return
      }
      defer { NotificationCenter.default.removeObserver(lifetime) }
      lifetime.task = requests[id]
      guard #available(iOS 26, macOS 26, *), SystemLanguageModel.default.availability == .available
      else {
        output.yield(.init(state: .unavailable, text: ""))
        return
      }
      let session = LanguageModelSession(
        model: SystemLanguageModel.default, instructions: args.instructions)
      var text = ""
      do {
        for try await snapshot in session.streamResponse(to: args.prompt) {
          try Task.checkCancellation()
          if text == snapshot.content { continue }
          text = snapshot.content
          output.yield(.init(state: .generating, text: text))
        }
        try Task.checkCancellation()
        output.yield(.init(state: text.isEmpty ? .failed : .complete, text: text))
      } catch {
        output.yield(.init(state: Task.isCancelled ? .aborted : .failed, text: text))
      }
    }
    requests[id] = task
    output.onTermination = { _ in task.cancel() }
    return stream
  }
}

@MainActor private final class ForegroundRequest: NSObject {
  var task: Task<Void, Never>?

  @objc private func stop(_ notification: Notification) { task?.cancel() }

  func observe(_ context: ExactModuleContext, _ call: CallContext) -> Bool {
    let center = NotificationCenter.default
    #if os(macOS)
      guard let window = try? context.window(call), window.isVisible, NSApp.isActive,
        !NSApp.isHidden
      else {
        return false
      }
      center.addObserver(
        self, selector: #selector(stop), name: NSApplication.willResignActiveNotification,
        object: NSApp)
      center.addObserver(
        self, selector: #selector(stop), name: NSApplication.willHideNotification, object: NSApp)
      center.addObserver(
        self, selector: #selector(stop), name: NSWindow.willCloseNotification, object: window)
      center.addObserver(
        self, selector: #selector(stop), name: NSWindow.willMiniaturizeNotification, object: window)
    #else
      guard let scene = try? context.windowScene(call), scene.activationState == .foregroundActive
      else { return false }
      center.addObserver(
        self, selector: #selector(stop), name: UIScene.willDeactivateNotification, object: scene)
    #endif
    return true
  }
}
