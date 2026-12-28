@MainActor final class PadKeys {
  private nonisolated static let pressed = Notification.Name("ExactPadPressed")
  private var tokens: [NSObjectProtocol] = []

  init(press: @escaping @MainActor (String) -> Void) {
    GCController.controllers().forEach(Self.listen)
    let center = NotificationCenter.default
    tokens = [
      center.addObserver(forName: .GCControllerDidConnect, object: nil, queue: .main) { note in
        guard let controller = note.object as? GCController else { return }
        MainActor.assumeIsolated { Self.listen(controller) }
      },
      center.addObserver(forName: Self.pressed, object: nil, queue: .main) { note in
        guard let name = note.object as? String else { return }
        MainActor.assumeIsolated { press(name) }
      },
    ]
  }

  deinit { tokens.forEach(NotificationCenter.default.removeObserver) }

  // A game can have its controllers report on a queue of its own.
  private nonisolated static func handler(
    _: ObjectIdentifier, _ name: String, _ game: GCControllerButtonValueChangedHandler?
  ) -> GCControllerButtonValueChangedHandler {
    { input, value, down in
      game?(input, value, down)
      guard down else { return }
      DispatchQueue.main.async { NotificationCenter.default.post(name: pressed, object: name) }
    }
  }
}

@MainActor func hearPads(_ screen: ScreenController) {
  let pads = PadKeys { [weak screen] name in
    guard let (host, scene, node) = screen?.padTarget(name) else { return }
    host.dispatchPress(node.node, generation: node.generation, snapshot: scene)
  }
  screen.keepPads(pads)
}
