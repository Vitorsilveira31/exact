import ExactAppModules
import ExactModules
import Foundation
import UIKit

extension ExactModuleContext {
  func hingeView(_ call: CallContext) throws -> UIView? { page }
}

@MainActor var page: UIView?

@main struct Readings {
  @MainActor static func main() async {
    let module = ExactSensorsModule(context: ExactModuleContext())
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app,
      userActivation: false, foreground: true)

    var readings = module.hingeChanges(context: call).makeAsyncIterator()
    let missing = await readings.next()
    precondition(missing?.status == HingeStatus.none && missing?.angle == nil)
    let end = await readings.next()
    precondition(end == nil, "a page without a hinge kept reading")

    let view = UIView()
    view.window = UIWindow()
    page = view
    let stream = module.hingeChanges(context: call)
    var next = stream.makeAsyncIterator()
    let hinge = view.interactions[0]
    for (from, status) in [
      (UIHinge.Status.closed, HingeStatus.closed), (.partiallyOpen, .partiallyOpen),
      (.fullyOpen, .fullyOpen), (.unknown, .unknown),
    ] {
      hinge.turn(UIHinge(from, .pi / 2))
      let reading = await next.next()
      precondition(reading?.status == status && reading?.angle == 90, "\(from)")
    }
    hinge.turn(nil)
    let gone = await next.next()
    precondition(gone?.status == HingeStatus.none && gone?.angle == nil)

    let center = NotificationCenter.default
    center.post(name: UIScene.didEnterBackgroundNotification, object: UIWindowScene())
    precondition(hinge.isEnabled, "another scene stopped this one")
    let scene = view.window!.windowScene!
    hinge.turn(UIHinge(.partiallyOpen, .pi / 2))
    center.post(name: UIScene.didEnterBackgroundNotification, object: scene)
    precondition(!hinge.isEnabled, "the hinge ran in the background")
    let previous = await next.next()
    precondition(previous?.angle == 90, "disabling the interaction erased the last reading")
    center.post(name: UIScene.willEnterForegroundNotification, object: scene)
    precondition(hinge.isEnabled, "the hinge did not return")

    let reader = Task { for await _ in stream {} }
    reader.cancel()
    await reader.value
    let deadline = ContinuousClock.now + .seconds(5)
    while !view.interactions.isEmpty && ContinuousClock.now < deadline { await Task.yield() }
    precondition(
      view.interactions.isEmpty && view.subviews.isEmpty, "the last reader left the hinge on")

    scene.activationState = .background
    let hidden = module.hingeChanges(context: call)
    precondition(!view.interactions[0].isEnabled, "a background read started the hinge")
    center.post(name: UIScene.willEnterForegroundNotification, object: scene)
    precondition(view.interactions[0].isEnabled)
    let window = view.window
    center.post(name: UIScene.didEnterBackgroundNotification, object: scene)
    view.window = nil
    scene.activationState = .foregroundActive
    center.post(name: UIScene.willEnterForegroundNotification, object: scene)
    precondition(!view.interactions[0].isEnabled, "the detached view started reading")
    view.window = window
    precondition(view.interactions[0].isEnabled, "reattaching missed the foreground")

    var resumed = hidden.makeAsyncIterator()
    view.interactions[0].turn(UIHinge(.partiallyOpen, .pi / 2))
    let current = await resumed.next()
    precondition(current?.angle == 90)

    let second = module.hingeChanges(context: call)
    precondition(view.interactions.count == 2)
    module.destroy()
    precondition(view.interactions.isEmpty, "destroy left an unconsumed observation attached")
    precondition(view.subviews.isEmpty)
    for stream in [hidden, second] {
      var iterator = stream.makeAsyncIterator()
      let end = await iterator.next()
      precondition(end == nil)
    }
  }
}
