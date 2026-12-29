import ExactModules
import UIKit

final class Page: UIView {
  var screen: UIWindow?
  var views: [UInt32: UIView] = [:]
  var modals: Page { self }
  var presentedWindow: UIWindow?
  override var window: UIWindow? { screen }
}

@MainActor func pressContext(_ view: Page) -> CallContext {
  let gesture = true
  let node: UInt32 = 7
  let sessionID: UInt64 = 1
  let generation: UInt64 = 1
  let owner: UInt64 = 1
  let ticket: UInt64 = 2
  // Insert the call context from NativeCalls.swift.
  return context
}

final class Scene: UIWindowScene {
  var state = UIScene.ActivationState.foregroundInactive
  override var activationState: UIScene.ActivationState {
    state
  }
}

final class Window: UIWindow {
  var shown: UIWindowScene?
  override var windowScene: UIWindowScene? {
    get { shown }
    set { shown = newValue }
  }
}

final class Screen: UIViewController {
  let page = Page()
  var presented: Screen?
  override var presentedViewController: UIViewController? { presented }
  override func loadView() { view = page }
}

@main struct Main {
  @MainActor static func main() async throws {
    // UIKit makes a window and its scene for a running app only. Leave both without an init.
    func bare<Value: UIResponder>(_ type: Value.Type) -> Value {
      let raw = class_createInstance(type, 0) as AnyObject
      return Unmanaged.passRetained(raw).takeUnretainedValue() as! Value
    }
    let (window, scene) = (bare(Window.self), bare(Scene.self))
    window.shown = scene
    let (screen, middle, top) = (Screen(), Screen(), Screen())
    let view = UIView()
    screen.view.addSubview(view)
    let host = ExactSDKHost(anchor: view)
    let module = ExactModuleContext()
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app, userActivation: false,
      foreground: false)
    host.begin(call) { true }
    host.bind(module, call, grants: [])

    do {
      _ = try module.windowScene(call)
      preconditionFailure("A page without a window has a scene")
    } catch ModuleCallError.declaredRefusal {}
    screen.page.screen = window
    scene.state = .foregroundActive
    try module.withActiveScene(call) { _ in preconditionFailure("No scene at start") }
    host.retire(call.requestId)
    var live = true
    host.begin(call, resolve: { _ in preconditionFailure("Unexpected presenter lookup") }) { live }
    host.bind(module, call, grants: [])
    let other = bare(Window.self)
    let second = bare(Scene.self)
    second.state = .foregroundActive
    other.shown = second
    var reviews: [UIWindowScene] = []
    func save(_ change: @escaping @MainActor () -> Void) async throws {
      await withCheckedContinuation { done in
        Task { @MainActor in
          change()
          done.resume()
        }
      }
      try module.withActiveScene(call) {
        precondition(host.ownsPresentation(call.requestId), "Unexpected presenter reservation")
        reviews.append($0)
      }
    }
    try await save { screen.page.screen = other }
    try await save { screen.page.screen = nil }
    try await save {
      screen.page.screen = window
      scene.state = .foregroundInactive
    }
    precondition(reviews.isEmpty)
    try await save { scene.state = .foregroundActive }
    precondition(reviews == [scene])
    let own = try module.windowScene(call)
    precondition(own === scene, "The scene of the page")
    // Two opaque full-screen routes cover the page, and only the upper one is in the window.
    screen.page.screen = nil
    (screen.presented, middle.presented) = (middle, top)
    _ = (middle.view, top.view)
    top.page.screen = window
    let covered = try module.windowScene(call)
    precondition(covered === scene, "The scene of a covered page")
    try await save {}
    precondition(reviews == [scene, scene], "The covering screen belongs to the same scene")
    // The scene can enter the background after an accepted press but before the picker starts.
    screen.page.presentedWindow = window
    scene.state = .background
    precondition(!pressContext(screen.page).foreground, "Accepted a background press")
    scene.state = .foregroundActive
    let press = pressContext(screen.page)
    precondition(press.foreground, "Lost a press in the covering route")
    host.begin(press, resolve: { _ in top }) { true }
    host.bind(module, press, grants: [])
    scene.state = .background
    do {
      let _: Bool = try await module.present(press) { _, _ in
        preconditionFailure("Presented in the background")
      }
      preconditionFailure("Accepted a background presentation")
    } catch ModuleCallError.busy(resource: "presentation") {}
    scene.state = .foregroundActive
    let shown: Bool = try await module.present(press) { presenter, reply in
      reply.send(presenter === top)
      return {}
    }
    precondition(shown, "Lost the visible presenter")
    host.retire(press.requestId)
    do {
      try await save { live = false }
      preconditionFailure("The session ended during the save")
    } catch ModuleCallError.cancelled {}
    live = true
    do {
      try await save { host.retire(call.requestId) }
      preconditionFailure("The request ended during the save")
    } catch ModuleCallError.cancelled {}
    precondition(reviews == [scene, scene])
    do {
      _ = try module.windowScene(call)
      preconditionFailure("A call that ended has a scene")
    } catch ModuleCallError.cancelled {}

    weak var departed: Scene?
    autoreleasepool {
      let transient = class_createInstance(Scene.self, 0) as! Scene
      departed = transient
      window.shown = transient
      host.begin(call) { true }
      host.bind(module, call, grants: [])
      window.shown = nil
    }
    precondition(departed == nil, "A live call kept its departed scene alive")
    host.retire(call.requestId)
  }
}
