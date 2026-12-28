import Foundation

// An `exact:http` hop whose body is a part of an app file (LLP 1185.002 D4). URLSession asks for
// the body as a stream, so at most the bound buffer and one read of it are in memory. The app's
// `fs.read` grant selects this source; without one, Links.swift has an empty installer.
private final class HttpUpload: HttpHop, StreamDelegate, @unchecked Sendable {
  private let file: FileHandle
  private let part: Range<Int64>
  // The session reports on this queue and the stream asks for bytes on it, so they take turns.
  private let queue = DispatchQueue(label: "exact.http.upload")
  private var at: Int64 = 0
  private var buffer = [UInt8](repeating: 0, count: 64 * 1024)
  private var output: OutputStream?
  private var task: URLSessionTask?
  private var failure: String?

  init(file: FileHandle, part: Range<Int64>, out: UnsafeRawPointer?, event: @escaping Event) {
    self.file = file
    self.part = part
    super.init(out: out, event: event)
  }

  func start(head: [String]) -> URLSessionDataTask? {
    let config = URLSessionConfiguration.ephemeral
    // The whole transfer has no limit. This one starts again whenever bytes move.
    config.timeoutIntervalForRequest = 60
    let reports = OperationQueue()
    reports.maxConcurrentOperationCount = 1
    reports.underlyingQueue = queue
    return prepare(head, config, queue: reports) { session, request in
      var request = request
      request.setValue(String(part.count), forHTTPHeaderField: "Content-Length")
      return session.uploadTask(withStreamedRequest: request)
    }
  }

  @objc(URLSession:task:needNewBodyStream:)
  func urlSession(
    _ session: URLSession, task: URLSessionTask,
    needNewBodyStream completionHandler: @escaping @Sendable (InputStream?) -> Void
  ) {
    drop()
    var input: InputStream?
    Stream.getBoundStreams(withBufferSize: 256 * 1024, inputStream: &input, outputStream: &output)
    at = part.lowerBound
    self.task = task
    output?.delegate = self
    CFWriteStreamSetDispatchQueue(output, queue)
    output?.open()
    completionHandler(input)
  }

  /// The stream does not retain its delegate, and an event can arrive after the last byte.
  private func drop() {
    guard let output else { return }
    output.delegate = nil
    CFWriteStreamSetDispatchQueue(output, nil)
    output.close()
    self.output = nil
  }

  func stream(_ stream: Stream, handle event: Stream.Event) {
    guard event == .hasSpaceAvailable, let output, stream === output else { return }
    let want = min(buffer.count, Int(part.upperBound - at))
    let got = pread(file.fileDescriptor, &buffer, want, at)
    guard got > 0 else {
      failure =
        got == 0 ? "the app file ended before its part was sent" : String(cString: strerror(errno))
      // Cancel first. Closing the stream here ends the body below its length, and URLSession
      // can crash when the task is cancelled at the same time.
      task?.cancel()
      return
    }
    at += Int64(max(0, output.write(buffer, maxLength: got)))
    if at == part.upperBound { drop() }
  }

  @objc(URLSession:task:didSendBodyData:totalBytesSent:totalBytesExpectedToSend:)
  func urlSession(
    _ session: URLSession, task: URLSessionTask, didSendBodyData bytesSent: Int64,
    totalBytesSent: Int64, totalBytesExpectedToSend: Int64
  ) { _ = event(out, 5, 0, nil, Int(totalBytesSent)) }

  override func urlSession(
    _ session: URLSession, task: URLSessionTask, didCompleteWithError error: Error?
  ) {
    drop()
    self.task = nil
    let short = failure.map {
      NSError(domain: "exact.http", code: 0, userInfo: [NSLocalizedDescriptionKey: $0])
    }
    super.urlSession(session, task: task, didCompleteWithError: short ?? error)
  }
}

func installIbexUpload(_ worker: UnsafeMutableRawPointer) {
  exact_http_upload_install(
    worker,
    { path, count in
      do {
        let name = String(decoding: UnsafeBufferPointer(start: path, count: count), as: UTF8.self)
        let file = try requestFiles().open(name).file
        let fd = fcntl(file.fileDescriptor, F_DUPFD_CLOEXEC, 0)
        return fd < 0 ? -errno : fd
      } catch {
        let error = error as NSError
        return -(error.domain == NSPOSIXErrorDomain ? Int32(error.code) : EINVAL)
      }
    },
    { head, headLen, fd, start, count, out, event in
      let text = String(decoding: UnsafeBufferPointer(start: head, count: headLen), as: UTF8.self)
      let file = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
      let part = Int64(start)..<Int64(start + count)
      let hop = HttpUpload(file: file, part: part, out: out, event: event!)
      let task = hop.start(head: text.components(separatedBy: "\n"))
      return task.map { Unmanaged.passRetained($0).toOpaque() }
    })
}
