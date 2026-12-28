import Foundation

/// The account door keeps this connection until it stops or the login retires.
private final class AccountStream {
  weak var owner: EventStreams?
  let stream: any StreamConnection
  let id: UInt64

  init(_ owner: EventStreams, _ stream: any StreamConnection, _ id: UInt64) {
    self.owner = owner
    self.stream = stream
    self.id = id
  }
}

func connectStream(
  _ owner: EventStreams, _ stream: any StreamConnection, _ id: UInt64, _ parts: [String]
) {
  guard let session = owner.sessionForStream else { return }
  let schemes = stream is EventStream ? ["http", "https"] : ["ws", "wss"]
  guard let url = URL(string: parts[0]), let scheme = url.scheme,
    schemes.contains(scheme.lowercased())
  else {
    owner.end(id, .failed, "The reader cannot open this stream address")
    return
  }
  let attempt = Unmanaged.passRetained(AccountStream(owner, stream, id))
  let status = exact_account_view_connect(session, id, attempt.toOpaque()) { raw, bytes, count in
    guard let raw else { return }
    let held = Unmanaged<AccountStream>.fromOpaque(raw)
    guard let bytes else {
      held.takeRetainedValue().stream.cancel()
      return
    }
    let connection = held.takeUnretainedValue()
    let request = UnsafeBufferPointer(start: bytes, count: count)
    let fields = request.split(separator: 0, omittingEmptySubsequences: false)
      .map { String(decoding: $0, as: UTF8.self) }
    connection.owner?.open(connection.stream, connection.id, fields)
  }
  guard status != 0 else { return }
  attempt.release()
  if status == 1 {
    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(20)) {
      [weak owner, weak stream] in
      guard let owner, let stream else { return }
      connectStream(owner, stream, id, parts)
    }
  } else if status == 2 {
    owner.end(id, .failed, "The account could not authorize the stream")
  } else {
    stream.cancel()
  }
}

// Opening a task can fail under the account door's credential lease.
// Return from the callback before posting the terminal input.
func finishStream(_ owner: EventStreams, _ id: UInt64, _ kind: StreamInput, _ text: String) {
  DispatchQueue.main.async { [weak owner] in
    owner?.send(id, kind, 0, Data(text.utf8))
  }
}
