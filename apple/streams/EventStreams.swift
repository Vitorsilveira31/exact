import Foundation
import ObjectiveC

#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

private let streamsKey = unsafeBitCast(EventStreams.self, to: UnsafeRawPointer.self)

func drainEventStreams(_ view: SessionView) {
  guard view.session != nil, objc_getAssociatedObject(view, streamsKey) == nil else { return }
  objc_setAssociatedObject(
    view, streamsKey, EventStreams(view), .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

func closeEventStreams(_ view: SessionView) {
  (objc_getAssociatedObject(view, streamsKey) as? EventStreams)?.close()
  objc_setAssociatedObject(view, streamsKey, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

/// What the engine hears. The number is the input's kind at the engine's boundary.
enum StreamInput: UInt32 {
  case open, bytes, closed, idle, failed, message, sent, refused
}

/// One connection, which tells its owner what it hears until it is cancelled.
protocol StreamConnection: AnyObject {
  func open(_ client: URLSession, _ request: URLRequest)
  /// The engine has read the last piece.
  func read()
  func send(_ text: String)
  func cancel()
}

/// Carries the connections of a session's declared streams (LLP 1016.000 D3). The engine decides
/// when each one opens and ends. Everything here runs on the main thread.
final class EventStreams: NSObject {
  private weak var view: SessionView?
  private var observer: CFRunLoopObserver?
  private var connections: [UInt64: any StreamConnection] = [:]
  private let client: URLSession
  private let started = ContinuousClock.now

  init(_ view: SessionView) {
    self.view = view
    let configuration = URLSessionConfiguration.ephemeral
    configuration.urlCache = nil
    configuration.httpCookieStorage = nil
    configuration.urlCredentialStorage = nil
    // Each stream holds a connection to its host for as long as it is open.
    configuration.httpMaximumConnectionsPerHost = 64
    client = URLSession(configuration: configuration, delegate: nil, delegateQueue: .main)
    super.init()
    // The carrier's own observer, with order 0, first takes the requests and cancellations.
    observer = CFRunLoopObserverCreateWithHandler(
      nil, CFRunLoopActivity.beforeWaiting.rawValue, true, 1
    ) { [weak self] _, _ in self?.poll() }
    CFRunLoopAddObserver(CFRunLoopGetMain(), observer, .commonModes)
  }

  func close() {
    observer.map(CFRunLoopObserverInvalidate)
    for id in connections.keys { drop(id) }
    client.invalidateAndCancel()
  }

  func poll() {
    guard let session = view?.session else { return }
    let ran = takeEventStreams(session, Unmanaged.passUnretained(self).toOpaque()) {
      context, kind, id, idle, wait, bytes, count in
      guard let context else { return }
      let request = UnsafeBufferPointer(start: bytes, count: count)
      Unmanaged<EventStreams>.fromOpaque(context).takeUnretainedValue()
        .run(kind, id, idle, wait, request)
    }
    guard ran else { return }
    view?.take()
    // The turn can release a request. The carrier takes it in another pass of the run loop.
    CFRunLoopWakeUp(CFRunLoopGetMain())
  }

  private func run(
    _ kind: UInt32, _ id: UInt64, _ idle: UInt32, _ wait: UInt32,
    _ request: UnsafeBufferPointer<UInt8>
  ) {
    switch kind {
    case 0:
      // The address, then each header's name and value, all ended by a zero byte.
      let parts = request.split(separator: 0, omittingEmptySubsequences: false)
        .map { String(decoding: $0, as: UTF8.self) }
      let limit = Duration.milliseconds(Int(idle))
      let socket = parts[0].lowercased().hasPrefix("ws") ? webSocket(self, id, limit) : nil
      let stream = socket ?? EventStream(self, id, limit)
      connections[id] = stream
      // The wall clock also counts while the device sleeps.
      DispatchQueue.main.asyncAfter(wallDeadline: .now() + .milliseconds(Int(wait))) {
        [weak self, weak stream] in
        guard let self, let stream else { return }
        connectStream(self, stream, id, parts)
      }
    case 1: connections[id]?.read()
    case 3: connections[id]?.send(String(decoding: request, as: UTF8.self))
    default: drop(id)
    }
  }

  var sessionForStream: UnsafeMutableRawPointer? { view?.session }

  func open(_ stream: any StreamConnection, _ id: UInt64, _ parts: [String]) {
    guard let url = URL(string: parts[0]) else {
      end(id, .failed, "The address is not a URL")
      return
    }
    // The engine names the idle limit. Foundation's own would end a quiet stream.
    var request = URLRequest(
      url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 604_800)
    for at in stride(from: 1, to: parts.count - 1, by: 2) {
      request.addValue(parts[at + 1], forHTTPHeaderField: parts[at])
    }
    stream.open(client, request)
  }

  private func drop(_ id: UInt64) {
    connections.removeValue(forKey: id)?.cancel()
  }

  func end(_ id: UInt64, _ kind: StreamInput, _ text: String = "") {
    drop(id)
    finishStream(self, id, kind, text)
  }

  /// The engine answers through `poll`, which waits for the input already in the queue.
  func send(_ id: UInt64, _ kind: StreamInput, _ status: Int, _ bytes: Data) {
    guard let session = view?.session else { return }
    let now = (.now - started) / .milliseconds(1)
    let ran = bytes.withUnsafeBytes {
      sendEventStream(
        session, id, kind.rawValue, UInt16(clamping: status),
        $0.bindMemory(to: UInt8.self).baseAddress, $0.count, now)
    }
    if ran { view?.take() }
    DispatchQueue.main.async { [weak self] in self?.poll() }
  }
}

final class EventStream: NSObject, StreamConnection, URLSessionDataDelegate {
  private weak var owner: EventStreams?
  private let id: UInt64, idle: Duration
  private var task: URLSessionDataTask?
  private var heard = ContinuousClock.now
  private var unread = Data(), reading = false, watching = false
  private var ended: (StreamInput, String)?

  init(_ owner: EventStreams, _ id: UInt64, _ idle: Duration) {
    (self.owner, self.id, self.idle) = (owner, id, idle)
  }

  /// Nothing more reaches the engine. The task holds its delegate until it completes.
  func cancel() {
    owner = nil
    task?.cancel()
  }

  func send(_: String) {}

  func open(_ client: URLSession, _ request: URLRequest) {
    guard ["https", "http"].contains(request.url?.scheme?.lowercased() ?? "") else {
      owner?.end(id, .failed, "The address is not an HTTP URL")
      return
    }
    let task = client.dataTask(with: request)
    task.delegate = self
    self.task = task
    heard = .now
    watch()
    task.resume()
  }

  /// One timer follows the last byte that the engine has read. The continuous clock also counts while the device sleeps.
  /// `read` starts it again after a turn.
  private func watch() {
    watching = owner != nil && !reading
    guard watching else { return }
    let left = heard + idle - .now
    if left <= .zero {
      owner?.end(id, .idle)
      return
    }
    let seconds = max(left, .milliseconds(100)) / .seconds(1)
    DispatchQueue.main.asyncAfter(wallDeadline: .now() + seconds) { [weak self] in self?.watch() }
  }

  func read() {
    (reading, heard) = (false, .now)
    if !watching { watch() }
    pump()
  }

  /// Give the engine a little at a time, so that a burst of events leaves room for input.
  private func pump() {
    guard !reading else { return }
    if !unread.isEmpty {
      let piece = Data(unread.prefix(1024))
      unread.removeFirst(piece.count)
      reading = true
      owner?.send(id, .bytes, 0, piece)
    } else if let (kind, text) = ended {
      owner?.end(id, kind, text)
    } else if task?.state == .suspended {
      task?.resume()
    }
  }

  func urlSession(
    _: URLSession, dataTask: URLSessionDataTask, didReceive response: URLResponse,
    completionHandler: @escaping (URLSession.ResponseDisposition) -> Void
  ) {
    heard = .now
    guard let http = response as? HTTPURLResponse else {
      completionHandler(.cancel)
      owner?.end(id, .failed, "The answer is not HTTP")
      return
    }
    completionHandler(.allow)
    let type = http.value(forHTTPHeaderField: "Content-Type") ?? ""
    owner?.send(id, .open, http.statusCode, Data(type.utf8))
  }

  func urlSession(_: URLSession, dataTask: URLSessionDataTask, didReceive data: Data) {
    unread.append(data)
    if unread.count > 65_536 { dataTask.suspend() }
    pump()
  }

  func urlSession(
    _: URLSession, task: URLSessionTask, willPerformHTTPRedirection _: HTTPURLResponse,
    newRequest _: URLRequest, completionHandler: @escaping (URLRequest?) -> Void
  ) { completionHandler(nil) }

  func urlSession(_: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
    // The system closes the sockets of a suspended app, which can be why no byte came.
    let quiet = !reading && unread.isEmpty && .now - heard >= idle
    ended = quiet ? (.idle, "") : error.map { (.failed, $0.localizedDescription) } ?? (.closed, "")
    pump()
  }
}
