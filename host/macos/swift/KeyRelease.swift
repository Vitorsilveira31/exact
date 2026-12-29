import AppKit

// The element that heard a press hears its release, also when a sheet covers the element or the
// focus has moved.
@MainActor final class MacHeldKeys {
  private weak var host: SessionView?
  private var held: [UInt16: (owner: ExactSceneTarget, press: NSEvent, focus: MacKeyFocus)] = [:]
  private var waiting: [(event: NSEvent, modifiers: NSEvent.ModifierFlags?)] = []
  private var observers: [NSObjectProtocol] = []

  func press(_ event: NSEvent, _ owner: ExactSceneTarget, _ host: SessionView) {
    // The queue presses this key again when its turn comes, perhaps at another element.
    if host.shortcutInput.queues({ $0 === event }) { return }
    if let old = held[event.keyCode] {
      if old.owner.node == owner.node, old.owner.generation == owner.generation { return }
      send(event)
    }
    held[event.keyCode] = (owner, event, host.macKeyFocus)
    self.host = host
    guard observers.isEmpty else { return }
    // AppKit sends the release to the app that is active then.
    observe(NSApplication.didResignActiveNotification) { keys, host in
      for key in keys.held.values { keys.release(key.press, host, modifiers: []) }
    }
    // An open menu keeps the change of a modifier key to itself.
    observe(NSMenu.didEndTrackingNotification) { keys, host in
      let down = NSEvent.modifierFlags
      for key in keys.held.values where key.press.type == .flagsChanged {
        if let flag = macModifier(key.press.keyCode)?.flag, down.contains(flag) { continue }
        keys.release(key.press, host, modifiers: down)
      }
    }
  }

  private func observe(
    _ name: NSNotification.Name, _ act: @escaping @MainActor (MacHeldKeys, SessionView) -> Void
  ) {
    observers.append(
      NotificationCenter.default.addObserver(forName: name, object: nil, queue: nil) {
        [weak self] _ in
        MainActor.assumeIsolated {
          if let self, let host = self.host { act(self, host) }
        }
      })
  }

  /// Returns false if no element heard the press, such as one that a click under the key mounted.
  func releaseModifier(_ event: NSEvent, _ host: SessionView) -> Bool {
    guard held[event.keyCode] != nil else { return false }
    send(event)
    return true
  }

  /// A release must not overtake its own press in the worker's queue. The queue can also end
  /// without a replay, so the release does not wait in it.
  func release(
    _ event: NSEvent, _ host: SessionView, modifiers: NSEvent.ModifierFlags? = nil
  ) {
    if host.shortcutInput.queues({ $0.type == .keyDown && $0.keyCode == event.keyCode }) {
      waiting.append((event, modifiers))
    } else {
      send(event, modifiers)
    }
  }

  func queueMoved(_ host: SessionView) {
    guard !waiting.isEmpty else { return }
    DispatchQueue.main.async { [weak host] in
      guard let host else { return }
      let events = host.heldKeys.waiting
      host.heldKeys.waiting = []
      for (event, modifiers) in events {
        host.heldKeys.release(event, host, modifiers: modifiers)
      }
    }
  }

  private func send(_ event: NSEvent, _ modifiers: NSEvent.ModifierFlags? = nil) {
    guard case (let owner, _, let focus)? = held.removeValue(forKey: event.keyCode), let host,
      let session = host.session, let snapshot = host.snapshot,
      snapshot.node(owner.node)?.generation == owner.generation
    else { return }
    let target = ExactSceneTarget(
      revision: snapshot.header.revision, node: owner.node, generation: owner.generation)
    let value = macKeyboardPayload(
      focus, owner.node, event, composing: false, up: true, held: modifiers)
    if postAppNativeEvent(session, target, 6, value, snapshot) || !macCoreOffMain { host.take() }
  }

  deinit { observers.forEach(NotificationCenter.default.removeObserver) }
}
