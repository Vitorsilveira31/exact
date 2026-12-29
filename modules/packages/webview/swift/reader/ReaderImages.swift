import Foundation
import WebKit

/// WebKit owns the requests. Only the main actor can stop one or deliver its result.
@MainActor final class ReaderImages: NSObject, WKURLSchemeHandler {
  typealias Read = @MainActor (String) async throws -> (String, Data)
  private let read: Read
  private let rules: String
  let policy: String
  let base: URL
  private var pending: [WKURLSchemeTask] = []
  private var running: [ObjectIdentifier: Task<Void, Never>] = [:]
  private var closed = false

  init(policy: String, rules: String, read: @escaping Read) {
    let host = UUID().uuidString.lowercased()
    base = URL(string: "exact-reader://\(host)/")!
    self.policy = policy.replacingOccurrences(of: "DOCUMENT", with: host)
    self.rules = rules.replacingOccurrences(of: "DOCUMENT", with: host)
    self.read = read
  }

  func view() async throws -> WKWebView {
    guard let store = WKContentRuleListStore.default() else {
      throw URLError(.cannotLoadFromNetwork)
    }
    // Each compile returns its own rules. Reuse the storage key so a quit between
    // compilation and removal cannot leave a file per document.
    let id = "exact.webview.reader.images"
    let list = try await store.compileContentRuleList(
      forIdentifier: id, encodedContentRuleList: rules)
    try? await store.removeContentRuleList(forIdentifier: id)
    guard let list, !closed else { throw CancellationError() }
    let config = WKWebViewConfiguration()
    config.setURLSchemeHandler(self, forURLScheme: base.scheme!)
    return localReaderView(scripts: false, list: list, base: config)
  }

  func webView(_ webView: WKWebView, start task: WKURLSchemeTask) {
    guard !closed else { return }
    pending.append(task)
    drain()
  }

  func webView(_ webView: WKWebView, stop task: WKURLSchemeTask) {
    pending.removeAll { $0 === task }
    running[ObjectIdentifier(task)]?.cancel()
  }

  func close() {
    closed = true
    pending.removeAll()
    for call in running.values { call.cancel() }
  }

  private func drain() {
    while running.count < 6, !pending.isEmpty {
      let task = pending.removeFirst()
      let key = ObjectIdentifier(task)
      running[key] = Task { [weak self, base, read] in
        defer {
          self?.running[key] = nil
          self?.drain()
        }
        guard !Task.isCancelled else { return }
        do {
          guard let url = task.request.url, url.absoluteString.hasPrefix(base.absoluteString)
          else { throw URLError(.unsupportedURL) }
          let path = url.absoluteString.dropFirst(base.absoluteString.count)
            .drop(while: { $0 == "/" }).prefix(while: { $0 != "#" })
          let (type, bytes) = try await read(String(path))
          guard
            ["image/png", "image/jpeg", "image/gif", "image/webp", "image/avif", "image/heic"]
              .contains(type),
            bytes.count <= 32 * 1024 * 1024
          else { throw URLError(.cannotDecodeContentData) }
          try Task.checkCancellation()
          task.didReceive(
            URLResponse(
              url: url, mimeType: type, expectedContentLength: bytes.count, textEncodingName: nil))
          if !Task.isCancelled { task.didReceive(bytes) }
          if !Task.isCancelled { task.didFinish() }
        } catch {
          if !Task.isCancelled { task.didFailWithError(URLError(.resourceUnavailable)) }
        }
      }
    }
  }
}
