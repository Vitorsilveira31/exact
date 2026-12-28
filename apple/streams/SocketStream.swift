import Foundation

func webSocket(_ owner: EventStreams, _ id: UInt64, _ idle: Duration) -> StreamConnection? {
  SocketStream(owner, id, idle)
}

/// One connection of a WebSocket source (LLP 1016.000 D13). The engine reads one message at a
/// time. The next ones leave the task ahead of it, because a failed send completes the task and
/// loses the messages still in it.
private final class SocketStream: NSObject, StreamConnection, URLSessionWebSocketDelegate {
  private weak var owner: EventStreams?
  private let id: UInt64, idle: Duration
  private var task: URLSessionWebSocketTask?
  private var heard = ContinuousClock.now
  private var reading = false, opened = false, watching = false
  private var unread: [String] = [], receives = 0
  private var ended: (StreamInput, String)?
  /// The sign of life after which the last ping left.
  private var asked: ContinuousClock.Instant?

  init(_ owner: EventStreams, _ id: UInt64, _ idle: Duration) {
    (self.owner, self.id, self.idle) = (owner, id, idle)
  }

  func open(_ client: URLSession, _ request: URLRequest) {
    let task = client.webSocketTask(with: request)
    task.delegate = self
    task.maximumMessageSize = 65_536
    self.task = task
    heard = .now
    watch()
    task.resume()
  }

  func cancel() {
    owner = nil
    task?.cancel(with: .normalClosure, reason: nil)
  }

  func send(_ text: String) {
    task?.send(.string(text)) { [weak self] error in
      guard let self else { return }
      owner?.send(id, .sent, error == nil ? 1 : 0, Data())
    }
  }

  func read() {
    (reading, heard) = (false, .now)
    if !watching { watch() }
    receive()
    pump()
  }

  /// Hold at most 16 messages of 64 KiB, those on their way included.
  private func receive() {
    while ended == nil, receives + unread.count < 16 {
      receives += 1
      task?.receive { [weak self] in self?.received($0) }
    }
  }

  private func received(_ result: Result<URLSessionWebSocketTask.Message, any Error>) {
    receives -= 1
    guard ended == nil else { return }
    switch result {
    case .success(.string(let text)):
      unread.append(text)
      receive()
    case .success:
      ended = (.refused, "Binary WebSocket message")
    case .failure(let error as NSError):
      // The task completes after any other failure, with the reason.
      guard error.domain == NSPOSIXErrorDomain, error.code == Int(EMSGSIZE) else { return }
      ended = (.refused, "Event exceeds 64 KiB")
    }
    pump()
  }

  /// The end waits for the turns of the messages before it.
  private func pump() {
    guard !reading else { return }
    if !unread.isEmpty {
      reading = true
      owner?.send(id, .message, 0, Data(unread.removeFirst().utf8))
    } else if let (kind, text) = ended {
      owner?.end(id, kind, text)
    }
  }

  /// One timer follows the last sign of life. The clocks also count while the device sleeps.
  /// Half the limit without one asks the server for a pong. `read` starts it again after a turn.
  private func watch() {
    watching = owner != nil && !reading
    guard watching else { return }
    let quiet = .now - heard
    if quiet >= idle {
      owner?.end(id, .idle)
      return
    }
    if opened, asked != heard, quiet >= idle / 2 { ping() }
    let next = quiet < idle / 2 ? idle / 2 : idle
    let seconds = max(next - quiet, .milliseconds(20)) / .seconds(1)
    DispatchQueue.main.asyncAfter(wallDeadline: .now() + seconds) { [weak self] in self?.watch() }
  }

  private func ping() {
    asked = heard
    task?.sendPing { [weak self] error in
      if error == nil { self?.heard = .now }
    }
  }

  func urlSession(
    _: URLSession, webSocketTask task: URLSessionWebSocketTask,
    didOpenWithProtocol accepted: String?
  ) {
    // A browser also fails a connection whose server does not take the subprotocol.
    let asked = task.originalRequest?.value(forHTTPHeaderField: "Sec-WebSocket-Protocol")
    guard asked == accepted else {
      owner?.end(id, .failed, "The server did not accept the WebSocket subprotocol")
      return
    }
    (heard, opened) = (.now, true)
    owner?.send(id, .open, 101, Data())
    receive()
  }

  func urlSession(
    _: URLSession, task: URLSessionTask, willPerformHTTPRedirection _: HTTPURLResponse,
    newRequest _: URLRequest, completionHandler: @escaping (URLRequest?) -> Void
  ) { completionHandler(nil) }

  func urlSession(_: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
    guard ended == nil else { return }
    let code = self.task?.closeCode.rawValue ?? 0
    // The system closes the sockets of a suspended app, which can be why no message came.
    if !reading, .now - heard >= idle {
      ended = (.idle, "")
    } else if let error {
      ended = (.failed, error.localizedDescription)
    } else {
      ended = code == 1000 ? (.closed, "") : (.failed, "WebSocket closed: \(code)")
    }
    pump()
  }
}
