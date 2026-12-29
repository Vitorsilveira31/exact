import Foundation
import Network

// A WebSocket of `dataActor`. The worker checked the address against the app's `net.websocket`
// grants. Each message waits for the actor's turn, so the engine and the main thread hear nothing.
// Links.swift has an empty installer in an app that opens none.
func installIbexSockets(_ worker: UnsafeMutableRawPointer) {
  exact_actor_socket_install(
    worker,
    { head, count, out, event in
      let text = String(decoding: UnsafeBufferPointer(start: head, count: count), as: UTF8.self)
      let socket = ActorSocket(out, event!)
      socket.queue.async { socket.open(text.components(separatedBy: "\n")) }
      return Unmanaged.passRetained(socket).toOpaque()
    },
    { handle, kind, code, bytes, count in
      let handle = Unmanaged<ActorSocket>.fromOpaque(handle!)
      if kind == 4 { return handle.release() }
      let data = Data(UnsafeBufferPointer(start: bytes, count: count))
      let socket = handle.takeUnretainedValue()
      socket.queue.async {
        switch kind {
        case 0: socket.send(.text, data)
        case 1: socket.send(.binary, data)
        case 2: socket.receive()
        default: socket.close(code, data)
        }
      }
    })
}

/// All commands and callbacks run on the same serial queue. A local close on a URLSession task
/// completes even without a reply. Network delivers the peer's close frame as a message.
/// https://developer.apple.com/documentation/network/nwprotocolwebsocket/metadata
private final class ActorSocket: @unchecked Sendable {
  typealias Event =
    @convention(c) (UnsafeRawPointer?, UInt8, UInt16, UnsafePointer<UInt8>?, Int) -> Void
  let queue = DispatchQueue(label: "exact.actor.socket")
  private let out: UnsafeRawPointer?
  private let event: Event
  private var connection: NWConnection?
  private enum State { case connecting, open, closing, ended }
  private var state = State.connecting

  init(_ out: UnsafeRawPointer?, _ event: @escaping Event) {
    (self.out, self.event) = (out, event)
  }

  deinit { event(out, 6, 0, nil, 0) }

  private func tell(_ kind: UInt8, _ code: UInt16 = 0, _ data: Data = Data()) {
    guard state != .ended else { return }
    if kind >= 4 {
      state = .ended
      connection?.cancel()
      connection = nil
    }
    data.withUnsafeBytes {
      event(out, kind, code, $0.bindMemory(to: UInt8.self).baseAddress, $0.count)
    }
  }

  private func fail(_ why: String) {
    tell(5, 0, Data(why.utf8))
  }

  func open(_ head: [String]) {
    guard let url = URL(string: head[0]) else { return fail("The address is not a URL") }
    let protocols = Array(head.dropFirst())
    let options = NWProtocolWebSocket.Options()
    options.autoReplyPing = true
    options.maximumMessageSize = 1 << 20
    options.setSubprotocols(protocols)
    let parameters = url.scheme == "ws" ? NWParameters.tcp : NWParameters.tls
    parameters.defaultProtocolStack.applicationProtocols.insert(options, at: 0)
    let socket = NWConnection(to: .url(url), using: parameters)
    connection = socket
    socket.stateUpdateHandler = { [self] status in
      switch status {
      case .ready:
        guard state == .connecting else { return }
        let metadata = connection?.metadata(definition: NWProtocolWebSocket.definition)
        let accepted = (metadata as? NWProtocolWebSocket.Metadata)?.selectedSubprotocol ?? ""
        guard protocols.isEmpty ? accepted.isEmpty : protocols.contains(accepted) else {
          return fail("The server did not accept the WebSocket subprotocol")
        }
        state = .open
        tell(0, 0, Data(accepted.utf8))
        // The actor asks for one more after each, so at most eight messages wait for it.
        for _ in 0..<8 { receive() }
      case .failed(let error):
        // Once open, reads carry the end. A failure can precede a buffered close frame.
        if state == .connecting { fail(error.localizedDescription) }
      case .waiting(let error): fail(error.localizedDescription)
      default: break
      }
    }
    socket.start(queue: queue)
    queue.asyncAfter(deadline: .now() + 30) { [weak self] in
      if self?.state == .connecting { self?.fail("The server did not answer") }
    }
  }

  func send(_ opcode: NWProtocolWebSocket.Opcode, _ data: Data, code: UInt16 = 0) {
    guard state == .open else { return }
    let metadata = NWProtocolWebSocket.Metadata(opcode: opcode)
    if opcode == .close {
      guard let close = try? NWProtocolWebSocket.CloseCode(rawValue: code) else {
        return fail("Invalid WebSocket close code \(code)")
      }
      metadata.closeCode = close
      state = .closing
    }
    let context = NWConnection.ContentContext(identifier: "message", metadata: [metadata])
    connection?.send(
      content: data, contentContext: context, isComplete: true,
      completion: .contentProcessed { [self, count = data.count] error in
        if let error { return fail(error.localizedDescription) }
        if opcode != .close, state != .ended { event(out, 3, 0, nil, count) }
      })
  }

  func receive(forClose: Bool = false) {
    connection?.receiveMessage { [self] data, context, _, error in
      let metadata = context?.protocolMetadata(definition: NWProtocolWebSocket.definition)
      guard let frame = metadata as? NWProtocolWebSocket.Metadata else {
        return fail(error?.localizedDescription ?? "The connection ended")
      }
      if forClose && frame.opcode != .close { return receive(forClose: true) }
      let bytes = data ?? Data()
      switch frame.opcode {
      case .close:
        switch frame.closeCode {
        case .protocolCode(let code): tell(4, code.rawValue, bytes)
        case .applicationCode(let code), .privateCode(let code): tell(4, code, bytes)
        @unknown default: fail("Unknown WebSocket close code")
        }
      case .text: tell(1, 0, bytes)
      case .binary: tell(2, 0, bytes)
      case .ping, .pong: if state == .open { receive() }
      default: fail("Unknown WebSocket message")
      }
    }
  }

  func close(_ code: UInt16, _ reason: Data) {
    guard state == .open else { return fail("The WebSocket closed before it opened") }
    send(.close, reason, code: code)
    // All eight reads may already have delivered messages. Only a size refusal has
    // already failed in the guest and needs no reply.
    if code != 1009 { receive(forClose: true) }
    queue.asyncAfter(deadline: .now() + 10) { [weak self] in
      self?.fail("The server did not answer the WebSocket close")
    }
  }
}
