import AppKit
import ExactAppModules

import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

@MainActor final class SessionView: NSView {
  var session: UnsafeMutableRawPointer? { Unmanaged.passUnretained(self).toOpaque() }
  var streamChecks = 0
  var replies: [(UInt64, Bool, Data)] = []
  var refusesSamples = false, timerRan = false, refused = 0, taken = 0
  func take() {
    precondition(refusesSamples, "reply after retirement")
    taken += 1
  }
}

@MainActor func macDefine(_ host: SessionView, _ term: String, _ node: UInt32, _ mount: UInt32)
  -> Bool
{
  preconditionFailure("A native request asked for a dictionary definition")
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
  if id < 42 { return true }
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

@MainActor func exact_app_modules_reply(
  _ session: UnsafeMutableRawPointer, _ id: UInt64, _ ok: Bool,
  _ data: UnsafePointer<UInt8>?, _ size: Int
) -> Bool {
  if id < 42 {
    let view = Unmanaged<SessionView>.fromOpaque(session).takeUnretainedValue()
    view.replies.append((id, ok, Data(UnsafeBufferPointer(start: data, count: size))))
  } else {
    precondition(id == 43 && !ok, "late reply")
  }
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

  let host = AppModuleHost.owned(by: view)
  host.services = sdk
  let edit = Task { @MainActor in
    precondition(Task.isCancelled, "an edit started after sign-out")
  }
  host.requests[4] = edit
  host.commands.append((5, { fatalError("a retired view received a command") }))
  var accepted: Bool?
  host.awaitingViews.append { accepted = $0 }
  let retired = await present(3) {
    AppModuleHost.detach(from: view)
  }
  await edit.value
  precondition(retired == .cancelled(requestId: 3))
  precondition(host.commands.isEmpty && accepted == false && host.requests.isEmpty)
  precondition(!sdk.ownsPresentation(3))
  let next = AppModuleHost.owned(by: view)
  precondition(next !== host && next.services == nil)
  AppModuleHost.detach(from: view)
}

@MainActor func verifyCommandReplies() throws {
  let view = SessionView()
  let host = AppModuleHost.owned(by: view)
  defer { AppModuleHost.detach(from: view) }
  let a = NativeMount()
  let b = NativeMount()
  let tag = "local-s3-one-tap-view"
  func show(_ mount: NativeMount, _ id: String, _ node: UInt32) throws {
    try mount.configure(
      owner: view, parent: view, node: node, generation: 1,
      payload: tag + "\0{\"@exact:id\":\"\(id)\",\"class\":\"initial\"}"
    ) { _, _ in }
  }
  func send(_ ticket: UInt64, _ id: String, _ name: String = "undo", _ args: [String: Any] = [:]) {
    let args = name == "undo" ? ["count": 1] : args
    host.commands.append((ticket, host.capture(tag: tag, id: id, command: name, args: args)))
  }
  func expect(_ ticket: UInt64, _ ok: Bool, _ text: String) throws {
    let (id, success, body) = view.replies.removeFirst()
    precondition(id == ticket && ok == success)
    if text.hasPrefix("{") {
      let actual = try JSONSerialization.jsonObject(with: body) as! NSDictionary
      let expected = try JSONSerialization.jsonObject(with: Data(text.utf8)) as! NSDictionary
      precondition(actual == expected)
    } else {
      precondition(
        body == Data(text.utf8), "unexpected reply on ticket \(ticket): \(body.count) bytes")
    }
  }
  try show(a, "a", 1)
  try show(b, "b", 2)
  host.applied(true)
  send(1, "a")
  send(2, "a")
  send(3, "a")
  send(4, "b")
  send(5, "a", "selection")
  send(6, "a", "inspect", ["inout": "AAEC"])
  send(7, "a", "index")
  send(42, "b")  // Retired before acknowledgement.
  completeModuleCommands(view, true, through: 3)
  precondition(view.replies.count == 3 && host.commands.count == 4)
  completeModuleCommands(view, true)
  completeModuleCommands(view, true)
  let one = #"{"changed":true,"remaining":1}"#
  try expect(1, true, one)
  try expect(2, true, #"{"changed":true,"remaining":0}"#)
  try expect(3, true, #"{"changed":false,"remaining":0}"#)
  try expect(4, true, one)
  try expect(5, true, "null")
  try expect(6, true, #""AAEC""#)
  try expect(
    7, false,
    "unsafeInteger\0The module result contains an integer outside the JavaScript safe integer range. Return a decimal string instead."
  )
  precondition(view.replies.isEmpty)

  send(8, "a")
  a.teardown()
  try show(a, "a", 1)
  completeModuleCommands(view, true)
  send(9, "a")
  try show(b, "a", 2)
  completeModuleCommands(view, true)
  send(10, "a")
  b.teardown()
  completeModuleCommands(view, true)
  send(11, "a")
  send(12, "a")
  completeModuleCommands(view, false, through: 11)
  precondition(host.commands.map(\.ticket) == [12], "refusal consumed a later command")
  for ticket: UInt64 in 8...11 { try expect(ticket, false, "targetGone\0") }
  completeModuleCommands(view, true)
  try expect(12, true, one)

  // AppKit retires all mounts if applying the delta throws.
  send(13, "a")
  send(14, "a")
  completeModuleCommands(view, false, through: 13)
  try expect(13, false, "targetGone\0")
  precondition(view.replies.isEmpty)
  a.teardown()
  try show(a, "a", 1)
  completeModuleCommands(view, true, through: 14)
  try expect(14, false, "targetGone\0")
  send(15, "a")
  completeModuleCommands(view, true)
  try expect(15, true, one)
  precondition(view.replies.isEmpty)
  a.teardown()
}
