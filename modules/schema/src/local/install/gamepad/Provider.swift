import ExactAppModules
import ExactModules
import GameController

final class GamepadModule: ExactModule {
  private var readers = [UUID: AsyncStream<[String]>.Continuation]()
  private var observers: [NSObjectProtocol] = []
  private var connected: [ObjectIdentifier: Set<String>] = [:]
  private var names: [String] = []

  func gamepadShortcuts(context: CallContext) -> AsyncStream<[String]> {
    if readers.isEmpty { start() }
    let id = UUID()
    let (stream, reader) = AsyncStream<[String]>.makeStream(bufferingPolicy: .bufferingNewest(1))
    readers[id] = reader
    reader.onTermination = { [weak self] _ in
      Task { @MainActor in
        guard let self else { return }
        self.readers[id] = nil
        if self.readers.isEmpty { self.stop() }
      }
    }
    reader.yield(names)
    return stream
  }

  private func start() {
    for event in [Notification.Name.GCControllerDidConnect, .GCControllerDidDisconnect] {
      let token = NotificationCenter.default.addObserver(forName: event, object: nil, queue: .main)
      {
        [weak self] note in
        guard let pad = note.object as? GCController else { return }
        let id = ObjectIdentifier(pad)
        let inputs = event == .GCControllerDidConnect ? Self.buttons(pad) : nil
        MainActor.assumeIsolated {
          guard let self else { return }
          self.connected[id] = inputs
          self.publish()
        }
      }
      observers.append(token)
    }
    for pad in GCController.controllers() { connected[ObjectIdentifier(pad)] = Self.buttons(pad) }
    publish()
  }

  private nonisolated static func buttons(_ pad: GCController) -> Set<String> {
    Set(PadInputs.buttons(pad).map { $0.0 })
  }

  private func publish() {
    let available = PadInputs.names.filter { name in
      connected.values.contains { $0.contains(name) }
    }
    guard available != names else { return }
    names = available
    for reader in readers.values { reader.yield(names) }
  }

  private func stop() {
    observers.forEach(NotificationCenter.default.removeObserver)
    observers.removeAll()
    connected.removeAll()
    names = []
  }

  override func destroy() {
    stop()
    for reader in readers.values { reader.finish() }
    readers.removeAll()
  }
}
