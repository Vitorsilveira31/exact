import Foundation

// What the readers of declared streams need from an app.

final class SessionView: NSObject {
  var session: UnsafeMutableRawPointer? = .init(bitPattern: 1)
  func take() {}
}

typealias Emit =
  @convention(c) (
    UnsafeMutableRawPointer?, UInt32, UInt64, UInt32, UInt32, UnsafePointer<UInt8>?, Int
  ) -> Void

/// Stands in for the engine. It asks for the next bytes at once and records what arrives.
final class Engine {
  var commands: [(kind: UInt32, id: UInt64, idle: UInt32, wait: UInt32, request: String)] = []
  var heard: [UInt64: [String]] = [:], bodies: [UInt64: String] = [:], largest = 0
  let names = ["open", "bytes", "closed", "idle", "failed", "message", "sent", "refused"]

  /// The WebSocket whose request ends with its first message.
  var retired: UInt64 = 0
  /// The WebSocket whose turns take 200 ms each and send an answer.
  var slow: UInt64 = 0
  /// The stream whose first read comes after 900 ms, longer than its idle limit.
  var stalled: UInt64 = 0
  var opened: (UInt64) -> Void = { _ in }

  private func read(_ id: UInt64) {
    let read = { self.commands.append((1, id, 0, 0, "")) }
    guard id == stalled else { return read() }
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.9, execute: read)
  }

  func receive(_ id: UInt64, _ kind: UInt32, _ status: UInt16, _ text: String) {
    guard kind == 1 else {
      let told = [4, 5, 7].contains(kind) ? String(text.prefix(60)) : "\(status)"
      heard[id, default: []].append("\(names[Int(kind)]) \(told)")
      if kind == 0 { opened(id) }
      if kind == 5, id == slow { Thread.sleep(forTimeInterval: 0.2) }
      if kind == 5, id == retired { commands.append((2, id, 0, 0, "")) }
      if kind == 5, id != retired { read(id) }
      if kind == 5, id == slow { commands.append((3, id, 0, 0, "ok")) }
      return
    }
    largest = max(largest, text.utf8.count)
    bodies[id, default: ""] += text
    // Connection 5 belongs to a request that ends with the first bytes.
    if id == 5 { commands.append((2, id, 0, 0, "")) } else { read(id) }
  }
}

let engine = Engine()

func takeEventStreams(
  _: UnsafeMutableRawPointer?, _ context: UnsafeMutableRawPointer?, _ emit: Emit
) -> Bool {
  let commands = engine.commands
  engine.commands = []
  for c in commands {
    let bytes = Array(c.request.utf8)
    emit(context, c.kind, c.id, c.idle, c.wait, bytes, bytes.count)
  }
  return false
}

func sendEventStream(
  _: UnsafeMutableRawPointer?, _ id: UInt64, _ kind: UInt32, _ status: UInt16,
  _ bytes: UnsafePointer<UInt8>?, _ count: Int, _: Double
) -> Bool {
  let text = String(decoding: UnsafeBufferPointer(start: bytes, count: count), as: UTF8.self)
  engine.receive(id, kind, status, text)
  return true
}

#if !ACCOUNT_STREAMS
  func connectStream(
    _ owner: EventStreams, _ stream: any StreamConnection, _ id: UInt64, _ parts: [String]
  ) {
    owner.open(stream, id, parts)
  }
  func finishStream(_ owner: EventStreams, _ id: UInt64, _ kind: StreamInput, _ text: String) {
    owner.send(id, kind, 0, Data(text.utf8))
  }
#endif
