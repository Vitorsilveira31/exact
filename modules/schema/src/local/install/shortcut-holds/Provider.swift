import AppKit
import Carbon
import ExactAppModules
import ExactModules
import os

final class ShortcutHoldsModule: ExactModule {
  private weak var current: Holds?

  func shortcutHolds(
    context: CallContext, args: LocalShortcutHolds_ShortcutHoldsStreamInput
  ) -> AsyncThrowingStream<ShortcutHold, Error> {
    AsyncThrowingStream(bufferingPolicy: .bufferingOldest(16)) { output in
      if let current, !current.retired {
        output.yield(ShortcutHold(phase: "unavailable", keys: "", reason: "busy"))
        output.finish()
        return
      }
      let holds = Holds(output, args.cancelOnEscape == true)
      current = holds
      // The taps borrow holds. Keep it alive through removal and any callback
      // already running on the main actor when a reader retires elsewhere.
      output.onTermination = { reason in
        guard case .cancelled = reason else { return }
        holds.retire()
        Task { @MainActor in holds.stop() }
      }
      holds.start(args.keys)
    }
  }

  override func destroy() {
    current?.stop()
    current = nil
  }
}

private struct Tap {
  let port: CFMachPort
  let source: CFRunLoopSource

  func remove() {
    CFRunLoopRemoveSource(CFRunLoopGetMain(), source, .commonModes)
    CFMachPortInvalidate(port)
  }
}

private struct Taps {
  var modifiers, escape: Tap?
}

@MainActor private final class Holds {
  private static let extraModifiers: CGEventFlags = [.maskShift, .maskCommand, .maskAlternate]
  private nonisolated let taps = OSAllocatedUnfairLock(uncheckedState: Taps?(.init()))
  var retired: Bool { taps.withLockUnchecked { $0 == nil } }
  private var armed: Bool { taps.withLockUnchecked { $0?.escape != nil } }
  let output: AsyncThrowingStream<ShortcutHold, Error>.Continuation
  let exclusive: Bool
  var observers = [NSObjectProtocol]()
  var watchdog: Timer?
  enum Position: String {
    case up
    case fn = "Fn"
    case chord = "Control+Fn"
    case waitForUp
  }
  var bindings = Set<Position>()
  var position = Position.up
  var active: String { bindings.contains(position) ? position.rawValue : "" }

  init(_ output: AsyncThrowingStream<ShortcutHold, Error>.Continuation, _ exclusive: Bool) {
    self.output = output
    self.exclusive = exclusive
  }

  func start(_ keys: [String]) {
    for key in keys {
      switch key {
      case "Fn", "Globe": bindings.insert(.fn)
      case "Control+Fn", "Fn+Control": bindings.insert(.chord)
      default: return fail("unsupported")
      }
    }
    guard !bindings.isEmpty else { return fail("unsupported") }
    guard authorized() else { return }
    guard tap(.flagsChanged) else { return fail("unsupported") }
    let center = NotificationCenter.default
    observers = [
      center.addObserver(
        forName: NSApplication.didBecomeActiveNotification, object: nil, queue: .main
      ) { [weak self] _ in
        MainActor.assumeIsolated { _ = self?.authorized() }
      },
      center.addObserver(
        forName: NSApplication.willTerminateNotification, object: nil, queue: .main
      ) { [weak self] _ in
        MainActor.assumeIsolated { self?.stop() }
      },
    ]
    send("ready")
  }

  private func authorized() -> Bool {
    guard let current = taps.withLockUnchecked({ $0 }) else { return false }
    if !CGPreflightListenEventAccess() {
      fail("input-monitoring")
    } else if exclusive && !AXIsProcessTrusted() {
      fail("accessibility")
    } else if IsSecureEventInputEnabled() {
      fail("secure-input")
    } else if let modifiers = current.modifiers, !CGEvent.tapIsEnabled(tap: modifiers.port) {
      fail("unsupported")
    } else if let escape = current.escape, !CGEvent.tapIsEnabled(tap: escape.port) {
      fail("unsupported")
    } else {
      return true
    }
    return false
  }

  private func tap(_ type: CGEventType) -> Bool {
    guard
      let port = CGEvent.tapCreate(
        tap: .cgSessionEventTap, place: .headInsertEventTap,
        options: type == .flagsChanged ? .listenOnly : .defaultTap,
        eventsOfInterest: 1 << type.rawValue,
        callback: { _, kind, event, data in
          let keyEvent = kind == .keyDown || kind == .flagsChanged
          let code = keyEvent ? Int(event.getIntegerValueField(.keyboardEventKeycode)) : 0
          if kind == .keyDown
            && (code != kVK_Escape || event.getIntegerValueField(.keyboardEventAutorepeat) != 0)
          {
            return Unmanaged.passUnretained(event)
          }
          let holds = Unmanaged<Holds>.fromOpaque(data!).takeUnretainedValue()
          let flags = keyEvent ? event.flags : []
          let consumed = MainActor.assumeIsolated { holds.handle(kind, code, flags) }
          return consumed ? nil : Unmanaged.passUnretained(event)
        }, userInfo: Unmanaged.passUnretained(self).toOpaque()
      )
    else { return false }
    guard let source = CFMachPortCreateRunLoopSource(nil, port, 0) else {
      CFMachPortInvalidate(port)
      return false
    }
    return taps.withLockUnchecked { current in
      guard current != nil else {
        CFMachPortInvalidate(port)
        return false
      }
      let tap = Tap(port: port, source: source)
      if type == .flagsChanged {
        current?.modifiers = tap
      } else {
        current?.escape = tap
      }
      CFRunLoopAddSource(CFRunLoopGetMain(), source, .commonModes)
      return true
    }
  }

  private func handle(_ kind: CGEventType, _ code: Int, _ flags: CGEventFlags) -> Bool {
    guard authorized() else { return false }
    switch kind {
    case .flagsChanged:
      change(code, flags)
    case .keyDown:
      guard armed, flags.contains(.maskSecondaryFn),
        flags.intersection(Self.extraModifiers).isEmpty,
        flags.contains(.maskControl) == (position == .chord)
      else { return false }
      let keys = active
      position = .waitForUp
      disarm()
      // This hold owns Escape even if reporting the cancellation overflows the stream.
      send("cancelled", keys)
      return true
    default:
      fail("unsupported")
    }
    return false
  }

  private func change(_ code: Int, _ flags: CGEventFlags) {
    // Navigation keys can carry the Fn flag. Only a physical Fn edge starts a hold.
    let control = code == kVK_Control || code == kVK_RightControl
    let extra = !flags.intersection(Self.extraModifiers).isEmpty
    guard code == kVK_Function || (position != .up && (control || extra)) else { return }
    let previous = active
    if !flags.contains(.maskSecondaryFn) {
      position = .up
    } else if position == .waitForUp || extra {
      position = .waitForUp
    } else if flags.contains(.maskControl) {
      position = .chord
    } else {
      position = position == .chord ? .waitForUp : .fn
    }
    guard previous != active else { return }
    if active.isEmpty { disarm() }
    if !previous.isEmpty && !send("released", previous) { return }
    guard !active.isEmpty else { return }
    if exclusive && !armed && !tap(.keyDown) {
      position = .waitForUp
      return fail("unsupported")
    }
    // Secure input or a revoked grant can hide the release without disabling the tap.
    if watchdog == nil {
      let timer = Timer(timeInterval: 0.25, repeats: true) { [weak self] _ in
        MainActor.assumeIsolated { _ = self?.authorized() }
      }
      RunLoop.main.add(timer, forMode: .common)
      watchdog = timer
    }
    send("pressed", active)
  }

  private func disarm() {
    watchdog?.invalidate()
    watchdog = nil
    taps.withLockUnchecked {
      $0?.escape?.remove()
      $0?.escape = nil
    }
  }

  private func fail(_ reason: String) {
    retire()
    if send(active.isEmpty ? "unavailable" : "cancelled", active, reason) { stop() }
  }

  @discardableResult
  private func send(_ phase: String, _ keys: String = "", _ reason: String = "") -> Bool {
    switch output.yield(ShortcutHold(phase: phase, keys: keys, reason: reason)) {
    case .enqueued: return true
    case .dropped:
      stop(
        throwing: ModuleCallError.declaredRefusal(reason: "Shortcut hold stream overflow."))
    default: stop()
    }
    return false
  }

  nonisolated func retire() {
    taps.withLockUnchecked {
      $0?.escape?.remove()
      $0?.modifiers?.remove()
      $0 = nil
    }
  }

  func stop(throwing error: Error? = nil) {
    retire()
    watchdog?.invalidate()
    watchdog = nil
    observers.forEach(NotificationCenter.default.removeObserver)
    observers.removeAll()
    output.finish(throwing: error)
  }
}
