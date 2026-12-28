import Foundation

@MainActor class ExactModule {
  let context = Context()
  func destroy() {}
}
struct CallContext {}
struct LocalScenes_RequestSceneArgs { let url: String }
struct SceneState {
  let supportsMultipleWindows: Bool
  let failedURL: String
}
enum ModuleCallError: Error {
  case invalidArgument(field: String, detail: String)
}
@MainActor final class Context {
  var interaction: UIInteraction?
  func attach(_ interaction: UIInteraction, for _: CallContext) throws {
    self.interaction = interaction
    interaction.view = self
  }
  func removeInteraction(_: UIInteraction) { interaction = nil }
}
struct UIDevice {
  enum Idiom { case phone }
  static let current = UIDevice()
  let userInterfaceIdiom = Idiom.phone
}
typealias UIInteraction = UIHingeInteraction
@MainActor final class UIHingeInteraction {
  struct Update { let hinge: Hinge? }
  struct Hinge {
    enum Status { case closed, fullyOpen, unknown }
    let status: Status
  }
  weak var view: Context?
  let changed: (UIHingeInteraction, Update) -> Void
  init(_ changed: @escaping (UIHingeInteraction, Update) -> Void) { self.changed = changed }
  func set(_ status: Hinge.Status) { changed(self, Update(hinge: Hinge(status: status))) }
}

@MainActor final class UIApplication {
  static let shared = UIApplication()
  var supportsMultipleScenes = true
  var refusals = [(Error) -> Void]()

  func requestSceneSessionActivation(
    _: Any?, userActivity: NSUserActivity, options: Any?, errorHandler: @escaping (Error) -> Void
  ) {
    precondition(userActivity.targetContentIdentifier?.hasPrefix("exact:new:") == true)
    precondition(userActivity.userInfo?["exactUrl"] as? String == "/card")
    refusals.append(errorHandler)
  }
}

@main struct Main {
  @MainActor static func main() async throws {
    alarm(10)
    let module = ScenesModule()
    let app = UIApplication.shared
    let call = CallContext()
    var reader = module.sceneState(context: call).makeAsyncIterator()
    let initial = await reader.next()!
    precondition(!initial.supportsMultipleWindows && initial.failedURL.isEmpty)
    module.context.interaction!.set(.fullyOpen)
    let open = await reader.next()!
    precondition(open.supportsMultipleWindows)
    let card = LocalScenes_RequestSceneArgs(url: "/card")
    for _ in 0..<2 {
      let submitted = try await module.requestScene(context: call, args: card)
      precondition(submitted)
    }
    app.refusals[0](CancellationError())
    await Task.yield()
    module.context.interaction!.set(.closed)
    let folded = await reader.next()!
    precondition(!folded.supportsMultipleWindows && folded.failedURL.isEmpty)
    app.refusals[1](CancellationError())
    let failed = await reader.next()!
    precondition(failed.failedURL == "/card")
    let other = LocalScenes_RequestSceneArgs(url: "/other")
    let submitted = try await module.requestScene(context: call, args: other)
    let unavailable = await reader.next()!
    precondition(!submitted && unavailable.failedURL == "/other" && app.refusals.count == 2)
    module.context.interaction!.set(.fullyOpen)
    let reopened = await reader.next()!
    precondition(reopened.supportsMultipleWindows && reopened.failedURL == "/other")
    module.destroy()
    precondition(module.context.interaction == nil)
    let end = await reader.next()
    precondition(end == nil)
  }
}
