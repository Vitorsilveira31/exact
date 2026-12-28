import AppKit
import ExactAppModules

import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

@MainActor final class SessionView: NSView {
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var streamChecks = 0
  var refusesSamples = false, timerRan = false, refused = 0, taken = 0
  func take() {
    precondition(refusesSamples, "reply after retirement")
    taken += 1
  }
}

func exact_app_modules_take(
  _ session: UnsafeMutableRawPointer, _ owner: UnsafeMutableRawPointer,
  _ activated: Bool,
  _ issue: (
    UnsafeMutableRawPointer?, UInt64, UInt64, UInt64, UInt64, Bool, UInt32, UInt32,
    UnsafePointer<UInt8>?, Int, UnsafePointer<UInt8>?, Int
  ) -> Void,
  _ cancel: (UnsafeMutableRawPointer?, UInt64) -> Void
) {
  let args: StaticString = #"{"default":"retired"}"#
  let calls: [(UInt64, StaticString)] = [(42, "local/one.read"), (43, "local/one.words")]
  for (id, name) in calls {
    issue(
      owner, id, 1, 1, 1, false, 0, 0, name.utf8Start, name.utf8CodeUnitCount,
      args.utf8Start, args.utf8CodeUnitCount)
  }
}

@MainActor func exact_app_modules_live(_ session: UnsafeMutableRawPointer, _ id: UInt64) -> Bool {
  // The read retires before invocation. The stream retires after it starts,
  // before the engine has sent the host a cancellation.
  guard id == 43 else { return false }
  let view = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  view.streamChecks += 1
  if view.refusesSamples { return true }
  return view.streamChecks == 1
}

@MainActor func exact_app_modules_publish(
  _ session: UnsafeMutableRawPointer, _ id: UInt64, _ data: UnsafePointer<UInt8>?, _ size: Int,
  _ needsTake: inout Bool
) -> Bool {
  let view = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
  precondition(view.refusesSamples, "published to a retired request")
  view.refused += 1
  needsTake = view.timerRan
  return false
}

func exact_app_modules_reply(
  _ session: UnsafeMutableRawPointer, _ id: UInt64, _ ok: Bool,
  _ data: UnsafePointer<UInt8>?, _ size: Int
) -> Bool {
  precondition(id == 43 && !ok, "late reply")
  return false
}

func exact_app_modules_issuer(
  _ session: UnsafeMutableRawPointer, _ id: UInt64, _ length: inout Int
) -> UnsafePointer<UInt8>? {
  let name: StaticString = "save"
  length = name.utf8CodeUnitCount
  return id == 43 ? name.utf8Start : nil
}

/// The test reads the lines that these refusals log.
@MainActor func refusePresentations() {
  let view = SessionView()
  let host = AppModuleHost.owned(by: view)
  func refuse(_ id: UInt64, _ target: String, pressed: Bool = false, live: Bool = true) {
    let context = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: id, origin: .app, userActivation: pressed,
      foreground: true)
    host.noteRefusal(view.session!, context, target, ModuleCallError.presentationRefused) { live }
  }
  refuse(43, "local/one.pick")
  refuse(43, "local/one.pick")
  refuse(42, "local/one.pick")
  refuse(43, "local/one.pressed", pressed: true)
  refuse(43, "local/one.retired", live: false)
  AppModuleHost.detach(from: view)
}

@MainActor func verifyRequestRetirement() async {
  let view = SessionView()
  view.pumpAppModules()
  let host = AppModuleHost.attached(to: view)!
  precondition(host.requests.count == 2)
  for request in host.requests.values { await request.value }
  precondition(host.requests.isEmpty && view.streamChecks >= 2)
  AppModuleHost.detach(from: view)
  await verifyRefusedSample(timerRan: true)
  await verifyRefusedSample(timerRan: false)
}

/// Only a refusal that ran a timer needs a presentation pass.
@MainActor func verifyRefusedSample(timerRan: Bool) async {
  let view = SessionView()
  view.refusesSamples = true
  view.timerRan = timerRan
  view.pumpAppModules()
  let host = AppModuleHost.attached(to: view)!
  for request in host.requests.values { await request.value }
  precondition(
    view.refused == 1 && view.taken == (timerRan ? 1 : 0), "\(view.refused) \(view.taken)")
  AppModuleHost.detach(from: view)
}

/// A call waits for the dialogs of its press. A second call in that time is refused.
@MainActor func verifyScreenWait() async {
  let view = NSView()
  let sdk = ExactSDKHost(anchor: view)
  let module = ExactModuleContext()
  func present(_ id: UInt64, wait: @escaping () async -> Void) async -> ModuleCallError? {
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: id, origin: .userGesture,
      userActivation: true, foreground: true)
    sdk.begin(call, wait: wait, live: { true })
    sdk.bind(module, call, grants: [])
    do {
      let _: Int = try await module.present(call) { _, _ in fatalError("no window") }
      return nil
    } catch { return error as? ModuleCallError }
  }
  var second: ModuleCallError?
  let first = await present(1) { second = await present(2) { fatalError("a second call waited") } }
  precondition(second == .busy(resource: "presentation"), "the first call did not wait")
  precondition(first == .presentationRefused, "the wait lost its call")
}
