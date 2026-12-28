@MainActor final class PadKeys {
  typealias Release = @MainActor () -> Void
  private struct Button: Hashable {
    let controller: ObjectIdentifier
    let name: String
  }
  private nonisolated static let changed = Notification.Name("ExactPadChanged")
  private var tokens: [NSObjectProtocol] = []
  private var held: [Button: Release] = [:]
  private var connected: Set<ObjectIdentifier> = []

  init(
    inactive: Notification.Name, belongs: @escaping @MainActor (Any?) -> Bool,
    press: @escaping @MainActor (String) -> Release?
  ) {
    GCController.controllers().forEach(connect)
    observe(.GCControllerDidConnect) { pads, object in
      if let controller = object as? GCController { pads.connect(controller) }
    }
    observe(.GCControllerDidDisconnect) { pads, object in
      guard let controller = object as? GCController else { return }
      let id = ObjectIdentifier(controller)
      pads.connected.remove(id)
      for button in pads.held.keys where button.controller == id {
        pads.held.removeValue(forKey: button)?()
      }
    }
    observe(inactive) { pads, object in
      guard belongs(object) else { return }
      let releases = pads.held.values
      pads.held.removeAll()
      for release in releases { release() }
    }
    observe(Self.changed) { pads, object in
      guard let (button, down) = object as? (Button, Bool),
        pads.connected.contains(button.controller)
      else { return }
      if !down {
        pads.held.removeValue(forKey: button)?()
      } else if pads.held[button] == nil {
        pads.held[button] = press(button.name)
      }
    }
  }

  private func observe(
    _ name: Notification.Name, _ act: @escaping @MainActor (PadKeys, Any?) -> Void
  ) {
    tokens.append(
      NotificationCenter.default.addObserver(forName: name, object: nil, queue: .main) {
        [weak self] note in
        MainActor.assumeIsolated {
          if let self { act(self, note.object) }
        }
      })
  }

  deinit { tokens.forEach(NotificationCenter.default.removeObserver) }

  private func connect(_ controller: GCController) {
    connected.insert(ObjectIdentifier(controller))
    Self.listen(controller)
  }

  // A game can have its controllers report on a queue of its own.
  private nonisolated static func handler(
    _ controller: ObjectIdentifier, _ name: String, _ game: GCControllerButtonValueChangedHandler?
  ) -> GCControllerButtonValueChangedHandler {
    let button = Button(controller: controller, name: name)
    return { input, value, down in
      game?(input, value, down)
      DispatchQueue.main.async {
        NotificationCenter.default.post(name: changed, object: (button, down))
      }
    }
  }
}
