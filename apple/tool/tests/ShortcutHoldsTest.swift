import AppKit
import Carbon

@MainActor class ExactModule { func destroy() {} }
struct CallContext {}
struct LocalShortcutHolds_ShortcutHoldsStreamInput {
  let keys: [String]
  let cancelOnEscape: Bool?
}
struct ShortcutHold: Sendable {
  let phase, keys, reason: String
}
enum ModuleCallError: Error { case declaredRefusal(reason: String) }

// Drive the installed callbacks with Quartz events without posting keys to the desktop.
@MainActor private final class Keyboard {
  var listen = true
  var trusted = true
  var refuse: CGEventType?
  var disabled: CFMachPort?
  weak var owner: AnyObject?
  var secure = false
  var taps = [CGEventType: (CFMachPort, CGEventTapCallBack, UnsafeMutableRawPointer?)]()

  func live(_ type: CGEventType) -> Bool {
    taps[type].map { CFMachPortIsValid($0.0) } ?? false
  }

  func waitForWatchdog() {
    let deadline = Date(timeIntervalSinceNow: 5)
    while live(.keyDown) && Date() < deadline {
      CFRunLoopRunInMode(.defaultMode, 0.05, true)
    }
  }

  func send(
    _ code: Int, _ flags: CGEventFlags, _ type: CGEventType = .flagsChanged, consumed: Bool = false
  ) {
    let tap = type == .keyDown ? type : .flagsChanged
    guard live(tap), let (_, callback, data) = taps[tap] else {
      precondition(type == .keyDown && !consumed)
      return
    }
    let event = CoreGraphics.CGEvent(
      keyboardEventSource: nil, virtualKey: CGKeyCode(code), keyDown: true)!
    event.type = type
    event.flags = flags
    let result = callback(OpaquePointer(bitPattern: 1)!, type, event, data)
    precondition(consumed ? result == nil : result?.takeUnretainedValue() === event)
  }
}

private let keyboard = TaskLocal<Keyboard?>(wrappedValue: nil)
@MainActor private func CGPreflightListenEventAccess() -> Bool { keyboard.get()!.listen }
@MainActor private func AXIsProcessTrusted() -> Bool { keyboard.get()!.trusted }
@MainActor private func IsSecureEventInputEnabled() -> Bool { keyboard.get()!.secure }

@MainActor private enum CGEvent {
  static func tapCreate(
    tap: CGEventTapLocation, place: CGEventTapPlacement, options: CGEventTapOptions,
    eventsOfInterest: CGEventMask, callback: @escaping CGEventTapCallBack,
    userInfo: UnsafeMutableRawPointer?
  ) -> CFMachPort? {
    let board = keyboard.get()!
    let type: CGEventType = options == .listenOnly ? .flagsChanged : .keyDown
    precondition(tap == .cgSessionEventTap && !board.live(type))
    precondition(eventsOfInterest == 1 << type.rawValue)
    if type == board.refuse { return nil }
    var context = CFMachPortContext()
    let port = CFMachPortCreate(nil, { _, _, _, _ in }, &context, nil)!
    board.owner = Unmanaged<AnyObject>.fromOpaque(userInfo!).takeUnretainedValue()
    board.taps[type] = (port, callback, userInfo)
    return port
  }

  static func tapIsEnabled(tap: CFMachPort) -> Bool {
    CFMachPortIsValid(tap) && keyboard.get()!.disabled !== tap
  }
}

@main struct Main {
  typealias Stream = AsyncThrowingStream<ShortcutHold, Error>

  @MainActor static func main() async throws {
    let board = Keyboard()
    try await keyboard.withValue(board) {
      let module = ShortcutHoldsModule()
      let fn: CGEventFlags = .maskSecondaryFn
      let both: CGEventFlags = [fn, .maskControl]
      let keys = ["Globe", "Fn+Control"]
      @MainActor func open(_ names: [String], _ cancel: Bool? = nil) -> Stream {
        module.shortcutHolds(
          context: CallContext(), args: .init(keys: names, cancelOnEscape: cancel))
      }
      @MainActor func check(_ stream: Stream, _ expected: [String]) async throws {
        module.destroy()
        precondition(!board.live(.flagsChanged) && !board.live(.keyDown))
        var values = [String]()
        for try await event in stream {
          values.append(
            [event.phase, event.keys, event.reason].filter { !$0.isEmpty }.joined(separator: " "))
        }
        precondition(values == expected, "Expected \(expected), got \(values)")
      }

      board.listen = false
      try await check(open([]), ["unavailable unsupported"])
      try await check(open(["Escape"]), ["unavailable unsupported"])
      let denied = open(keys)
      board.listen = true
      let retry = open(keys)
      try await check(retry, ["ready"])
      try await check(denied, ["unavailable input-monitoring"])
      board.refuse = .flagsChanged
      try await check(open(keys), ["unavailable unsupported"])
      board.refuse = nil
      board.trusted = false
      try await check(open(keys, true), ["unavailable accessibility"])
      let passive = open(keys)
      board.send(kVK_RightControl, both)
      board.send(kVK_Function, fn)
      board.send(kVK_Function, fn)
      precondition(!board.live(.keyDown))
      board.send(kVK_Control, both)
      board.send(kVK_Control, fn)
      board.send(kVK_Control, both)
      board.send(kVK_Function, .maskControl)
      board.send(kVK_Function, both)
      board.send(kVK_Function, .maskControl)
      board.send(kVK_Control, [])
      let transfer = ["ready", "pressed Fn", "released Fn", "pressed Control+Fn"]
      try await check(
        passive, transfer + ["released Control+Fn", "pressed Control+Fn", "released Control+Fn"])

      board.trusted = true
      let exclusive = open(["Fn", "Control+Fn"], true)
      precondition(!board.live(.keyDown))
      board.send(kVK_Function, fn)
      let second = open(keys)
      board.send(kVK_RightControl, both)
      board.send(kVK_Space, both, .keyDown)
      board.send(kVK_Escape, [both, .maskCommand], .keyDown)
      board.send(kVK_Escape, both, .keyDown, consumed: true)
      precondition(!board.live(.keyDown))
      board.send(kVK_Escape, both, .keyDown)
      board.send(kVK_RightControl, fn)
      board.send(kVK_Function, [])
      board.send(kVK_Function, fn)
      board.send(kVK_Function, [])
      precondition(!board.live(.keyDown))
      try await check(exclusive, transfer + ["cancelled Control+Fn", "pressed Fn", "released Fn"])
      try await check(second, ["unavailable busy"])

      let modified = open(keys, true)
      for extra: CGEventFlags in [.maskCommand, .maskAlternate, .maskShift] {
        for binding in [fn, both] {
          board.send(kVK_Function, [binding, extra])
          precondition(!board.live(.keyDown))
          board.send(kVK_Function, extra)
        }
      }
      board.send(kVK_Function, fn)
      board.send(kVK_Control, [both, .maskShift])
      precondition(!board.live(.keyDown))
      board.send(kVK_Control, fn)
      board.send(kVK_Function, [])
      try await check(modified, ["ready", "pressed Fn", "released Fn"])

      let single = open(["Fn", "Globe"], true)
      board.send(kVK_Function, fn)
      board.send(kVK_Control, both)
      precondition(!board.live(.keyDown))
      board.send(kVK_Control, fn)
      board.send(kVK_Function, [])
      board.send(kVK_Function, both)
      board.send(kVK_Control, fn)
      try await check(single, ["ready", "pressed Fn", "released Fn"])

      for (code, flag) in [
        (kVK_Shift, CGEventFlags.maskShift), (kVK_Option, .maskAlternate),
        (kVK_Command, .maskCommand),
      ] {
        let chord = open(["Control+Fn"], true)
        board.send(kVK_Function, fn)
        board.send(code, [fn, flag])
        board.send(code, fn)
        board.send(kVK_Control, both)
        precondition(!board.live(.keyDown))
        board.send(kVK_Function, .maskControl)
        board.send(kVK_Function, both)
        precondition(board.live(.keyDown))
        board.send(code, [both, flag])
        precondition(!board.live(.keyDown))
        board.send(code, both)
        board.send(kVK_Function, .maskControl)
        try await check(chord, ["ready", "pressed Control+Fn", "released Control+Fn"])

        let plain = open(keys, true)
        board.send(kVK_Function, fn)
        board.send(code, [fn, flag])
        precondition(!board.live(.keyDown))
        board.send(code, fn)
        board.send(kVK_Control, both)
        try await check(plain, ["ready", "pressed Fn", "released Fn"])
      }

      board.refuse = .keyDown
      let failed = open(keys, true)
      board.send(kVK_Function, fn)
      try await check(failed, ["ready", "unavailable unsupported"])
      board.refuse = nil
      for loss in [false, true] {
        let lost = open(["Fn"], true)
        board.send(kVK_Function, fn)
        board.trusted = !loss
        board.send(kVK_Escape, fn, loss ? .keyDown : .tapDisabledByTimeout)
        precondition(!board.live(.keyDown) && !board.live(.flagsChanged))
        try await check(
          lost, ["ready", "pressed Fn", "cancelled Fn " + (loss ? "accessibility" : "unsupported")])
      }
      board.trusted = true
      for type: CGEventType in [.flagsChanged, .keyDown] {
        let disabled = open(keys, true)
        board.send(kVK_Function, fn)
        board.disabled = board.taps[type]?.0
        precondition(board.live(type))
        NotificationCenter.default.post(
          name: NSApplication.didBecomeActiveNotification, object: nil)
        precondition(!board.live(.keyDown) && !board.live(.flagsChanged))
        try await check(disabled, ["ready", "pressed Fn", "cancelled Fn unsupported"])
      }
      for activate in [true, false] {
        let secure = open(keys, true)
        board.send(kVK_Function, fn)
        board.secure = true
        if activate {
          NotificationCenter.default.post(
            name: NSApplication.didBecomeActiveNotification, object: nil)
        } else {
          // Secure input can hide the release without an activation or another key event.
          board.waitForWatchdog()
        }
        precondition(!board.live(.keyDown) && !board.live(.flagsChanged))
        try await check(secure, ["ready", "pressed Fn", "cancelled Fn secure-input"])
        board.secure = false
      }

      // The stream owns the callbacks even if the module goes away first.
      var other: ShortcutHoldsModule? = ShortcutHoldsModule()
      let orphan = other!.shortcutHolds(
        context: CallContext(), args: .init(keys: keys, cancelOnEscape: true))
      board.send(kVK_Function, fn)
      let sources = board.taps.values.map { CFMachPortCreateRunLoopSource(nil, $0.0, 0)! }
      func installed(_ source: CFRunLoopSource) -> Bool {
        CFRunLoopContainsSource(CFRunLoopGetMain(), source, .defaultMode)
      }
      other = nil
      precondition(board.owner != nil && sources.allSatisfy(installed))
      NotificationCenter.default.post(name: NSApplication.willTerminateNotification, object: nil)
      precondition(board.owner == nil && !sources.contains(where: installed))
      try await check(orphan, ["ready", "pressed Fn"])

      // Check synchronously, before a queued main actor task can run.
      _ = open(keys, true)
      precondition(!board.live(.flagsChanged))
      withExtendedLifetime(open(keys, true)) { board.send(kVK_Function, fn) }
      precondition(!board.live(.keyDown) && !board.live(.flagsChanged))
      board.send(kVK_Escape, fn, .keyDown)
      let next = open(keys, true)
      await Task { @MainActor in }.value
      board.send(kVK_Function, fn)
      NotificationCenter.default.post(name: NSApplication.willTerminateNotification, object: nil)
      precondition(!board.live(.keyDown) && !board.live(.flagsChanged))
      try await check(next, ["ready", "pressed Fn"])

      for cancel in [false, true] {
        let full = open(keys, true)
        // Ready, seven completed holds and one press fill all 16 slots.
        for _ in 0..<7 {
          board.send(kVK_Function, fn)
          board.send(kVK_Function, [])
        }
        board.send(kVK_Function, fn)
        if cancel {
          board.send(kVK_Escape, fn, .keyDown, consumed: true)
        } else {
          board.send(kVK_Function, [])
        }
        precondition(!board.live(.keyDown) && !board.live(.flagsChanged))
        do {
          for try await _ in full {}
          preconditionFailure("Lost an edge without reporting overflow")
        } catch ModuleCallError.declaredRefusal {}
      }
    }
  }
}
