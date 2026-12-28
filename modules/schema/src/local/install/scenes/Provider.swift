import ExactAppModules
import ExactModules
import UIKit

final class ScenesModule: ExactModule {
  private var readers = [UUID: AsyncStream<SceneState>.Continuation]()
  private var interaction: UIInteraction?
  private var closed = false
  private var supported: Bool { UIApplication.shared.supportsMultipleScenes && !closed }
  private var available = false
  private var failedURL = ""
  private var latest: UUID?

  private var state: SceneState {
    SceneState(supportsMultipleWindows: available, failedURL: failedURL)
  }

  func sceneState(context call: CallContext) -> AsyncStream<SceneState> {
    if readers.isEmpty {
      // On a closed Duo, the app still supports scenes but the outer display cannot open one.
      if #available(iOS 27.1, *), UIApplication.shared.supportsMultipleScenes,
        UIDevice.current.userInterfaceIdiom == .phone
      {
        // The first hinge update can arrive after the scene becomes active.
        closed = true
        let hinge = UIHingeInteraction { [weak self] _, update in
          guard let self, let status = update.hinge?.status else { return }
          let folded = status == .closed || status == .unknown
          if folded != self.closed {
            self.closed = folded
            self.update()
          }
        }
        do {
          try context.attach(hinge, for: call)
          interaction = hinge
        } catch {
          return AsyncStream { $0.finish() }
        }
      }
      available = supported
    }
    let id = UUID()
    let (stream, reader) = AsyncStream<SceneState>.makeStream(bufferingPolicy: .bufferingNewest(1))
    readers[id] = reader
    reader.onTermination = { [weak self] _ in
      Task { @MainActor in
        guard let self else { return }
        self.readers[id] = nil
        if self.readers.isEmpty { self.stop() }
      }
    }
    reader.yield(state)
    return stream
  }

  private func update(failure: String? = nil) {
    let current = supported
    let url = failure ?? failedURL
    guard current != available || url != failedURL else { return }
    available = current
    failedURL = url
    for reader in readers.values { reader.yield(state) }
  }

  func requestScene(context _: CallContext, args: LocalScenes_RequestSceneArgs) async throws -> Bool
  {
    let url = args.url
    guard url.hasPrefix("/"), !url.hasPrefix("//") else {
      throw ModuleCallError.invalidArgument(
        field: "url", detail: "Use an app path starting with /.")
    }
    let id = UUID()
    latest = id
    let app = UIApplication.shared
    guard supported else {
      update(failure: url)
      return false
    }
    update(failure: "")
    let activity = NSUserActivity(activityType: "exact.window.open")
    activity.userInfo = ["exactUrl": url, "rooted": true, "reuse": false]
    activity.requiredUserInfoKeys = ["exactUrl", "rooted", "reuse"]
    activity.targetContentIdentifier = "exact:new:\(id)"
    app.requestSceneSessionActivation(nil, userActivity: activity, options: nil) { [weak self] _ in
      Task { @MainActor in
        guard let self, self.latest == id else { return }
        self.update(failure: url)
      }
    }
    return true
  }

  private func stop() {
    if let interaction { interaction.view?.removeInteraction(interaction) }
    interaction = nil
    closed = false
  }

  override func destroy() {
    latest = nil
    stop()
    for reader in readers.values { reader.finish() }
    readers.removeAll()
  }
}
