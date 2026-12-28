import GameController

@MainActor class ExactModule {
  func destroy() {}
}
struct CallContext {}

@MainActor let initial = GCController.withMicroGamepad()

@main struct Main {
  @MainActor static func main() async {
    alarm(10)  // A missing stream update must fail the test.
    let module = GamepadModule()
    await module.checkReaderLifetime()
    var reader = module.gamepadShortcuts(context: CallContext()).makeAsyncIterator()
    let small = await reader.next()!
    precondition(small.contains("GamepadA") && small.contains("GamepadDPadUp"))
    precondition(!small.contains("GamepadB") && !small.contains("GamepadLeftThumbstick"))
    let full = GCController.withExtendedGamepad()
    let center = NotificationCenter.default
    center.post(name: .GCControllerDidConnect, object: full)
    let both = await reader.next()!
    precondition(both.contains("GamepadB") && both.filter { $0 == "GamepadA" }.count == 1)
    center.post(name: .GCControllerDidConnect, object: full)
    center.post(name: .GCControllerDidDisconnect, object: full)
    let remaining = await reader.next()
    precondition(remaining == small)
    center.post(name: .GCControllerDidDisconnect, object: initial)
    let empty = await reader.next()
    precondition(empty == [])
    module.destroy()
    let closed = await reader.next()
    precondition(closed == nil)
  }
}

extension GamepadModule {
  fileprivate func checkReaderLifetime() async {
    var reader: AsyncStream<[String]>.Iterator? = gamepadShortcuts(context: CallContext())
      .makeAsyncIterator()
    let small = await reader!.next()!
    let full = GCController.withExtendedGamepad()
    NotificationCenter.default.post(name: .GCControllerDidConnect, object: full)
    reader = nil
    reader = gamepadShortcuts(context: CallContext()).makeAsyncIterator()
    let current = await reader!.next()!
    precondition(current.contains("GamepadB"))
    while readers.count > 1 { await Task.yield() }
    NotificationCenter.default.post(name: .GCControllerDidDisconnect, object: full)
    let remaining = await reader!.next()
    precondition(remaining == small)
    let released = observers.map { token in
      { [weak token = token as AnyObject] in token == nil }
    }
    precondition(released.count == 2 && released.allSatisfy { !$0() })
    reader = nil
    while !readers.isEmpty { await Task.yield() }
    precondition(released.allSatisfy { $0() })
  }
}
