import ExactAppModules
import ExactModules

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

final class WindowResizeModule: ExactModule {
  typealias Stream = AsyncThrowingStream<WindowResize, Error>
  // Each reader counts the drags that end while it reads.
  private var readers = [UUID: (stream: Stream.Continuation, last: WindowResize)]()
  private var active = false
  private var stop: (() -> Void)?

  func windowResize(context call: CallContext) -> Stream {
    let (stream, reader) = Stream.makeStream(bufferingPolicy: .bufferingOldest(16))
    if readers.isEmpty {
      do {
        try observe(call)
      } catch {
        reader.finish(throwing: error)
        return stream
      }
    }
    let id = UUID()
    let state = WindowResize(active: active, completed: 0)
    readers[id] = (reader, state)
    reader.onTermination = { [weak self] _ in
      Task { @MainActor in
        guard let self else { return }
        self.readers[id] = nil
        if self.readers.isEmpty { self.disconnect() }
      }
    }
    reader.yield(state)
    return stream
  }

  private func observe(_ call: CallContext) throws {
    #if os(macOS)
      let window = try context.window(call)
      let center = NotificationCenter.default
      let tokens = [
        NSWindow.willStartLiveResizeNotification, NSWindow.didEndLiveResizeNotification,
      ]
      .map { name in
        center.addObserver(forName: name, object: window, queue: .main) { [weak self] _ in
          MainActor.assumeIsolated {
            self?.update(name == NSWindow.willStartLiveResizeNotification)
          }
        }
      }
      stop = { tokens.forEach(center.removeObserver) }
      update(window.inLiveResize)
    #else
      guard #available(iOS 26.0, *) else {
        throw ModuleCallError.declaredRefusal(reason: "windowResize needs iOS 26 or later.")
      }
      let scene = try context.windowScene(call)
      let token = scene.observe(\.effectiveGeometry, options: [.initial, .new]) {
        [weak self] scene, _ in
        MainActor.assumeIsolated { self?.update(scene.effectiveGeometry.isInteractivelyResizing) }
      }
      stop = { token.invalidate() }
    #endif
  }

  private func update(_ now: Bool) {
    guard now != active else { return }
    active = now
    for (id, reader) in readers {
      let state = WindowResize(active: now, completed: reader.last.completed + (now ? 0 : 1))
      readers[id]?.last = state
      if case .dropped = reader.stream.yield(state) {
        reader.stream.finish(
          throwing: ModuleCallError.declaredRefusal(reason: "Window resize stream overflow."))
      }
    }
  }

  private func disconnect() {
    stop?()
    stop = nil
    active = false
  }

  override func destroy() {
    disconnect()
    for reader in readers.values { reader.stream.finish() }
    readers.removeAll()
  }
}
