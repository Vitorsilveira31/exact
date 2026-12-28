import Foundation

// The opener records each URL the system would receive.
enum SceneNativeEvent { case urlresult }
struct Target {
  let id: UInt32
  let generation: UInt32
  var target: Self { self }
}
@MainActor final class SessionView {
  var session: Int? = 1
  var snapshot: SessionView? { self }
  var generation: UInt32 = 1
  var replies: [String] = []
  func nativeTarget(_ id: UInt32) -> Target? { Target(id: id, generation: generation) }
  func node(_ id: UInt32) -> Target? { nativeTarget(id) }
  func nativeInput(_ target: Target, _: SceneNativeEvent, value: String, reportError: Bool) {
    replies.append("\(target.id) \(value)")
  }
}

@MainActor final class UIApplication {
  static let openSettingsURLString = "app-settings:"
  static let shared = UIApplication()
  var opened: [URL] = []
  var queries: [URL] = []
  var installed = true
  var completion: ((Bool) -> Void)?
  func canOpenURL(_ url: URL) -> Bool {
    queries.append(url)
    return installed
  }
  func open(_ url: URL, completionHandler: @escaping (Bool) -> Void) {
    opened.append(url)
    completion = completionHandler
  }
}

@MainActor func checkOpenURL() -> Bool {
  var passed = true
  func expect(_ condition: Bool, _ what: String) {
    if !condition {
      print("FAIL \(what)")
      passed = false
    }
  }
  let allowed: [String: Any] = [
    "LSApplicationQueriesSchemes": ["sms"],
    "CFBundleURLTypes": [["CFBundleURLSchemes": ["exact3", "com.Example.Notes"]]],
  ]
  for text in [
    "https://example.com/a?b=c", "HTTP://example.com", "mailto:a@example.com",
    "tel:+15555550100", "sms:+15555550100", "exact3:///notes", "com.example.notes:/x",
    "app-settings:",
  ] {
    expect(SessionView.allowedURL(text, in: allowed) != nil, "opens \(text)")
  }
  for text in [
    "javascript:alert(1)", "data:text/html,hi", "file:///etc/hosts", "vscode://file/a",
    "example.com", "/relative", "", "app-settings:root",
  ] {
    expect(SessionView.allowedURL(text, in: allowed) == nil, "refuses \(text)")
  }
  let declared: [String: Any] = [
    "LSApplicationQueriesSchemes": ["javascript"],
    "CFBundleURLTypes": [["CFBundleURLSchemes": ["DATA"]]],
  ]
  for text in ["javascript:alert(1)", "data:text/html,hi"] {
    expect(SessionView.allowedURL(text, in: declared) == nil, "refuses declared \(text)")
  }

  let view = SessionView()
  func words(_ text: String) -> [(UInt32, UInt32)] {
    text.unicodeScalars.map { (58, $0.value) }
  }
  let start: [(UInt32, UInt32)] = [(57, 0)]
  let end: [(UInt32, UInt32)] = [(59, 0)]
  let address = words("https://example.com/")
  for batch in [
    start + address + end,
    start + words("javascript:x") + end,
    start + address + [(58, 0xD800)] + end,
    address + end,
    start + address,
    start + address + start + end,
    [(57, 7)] + address + [(59, 2)],
    start + words("mailto:a@example.com") + end,
  ] {
    view.openURLCommand(batch[...])
  }
  let opened = UIApplication.shared.opened.map(\.absoluteString)
  expect(opened == ["https://example.com/", "mailto:a@example.com"], "opened \(opened)")
  let app = UIApplication.shared
  let url = words("sms:1")
  func send(_ id: UInt32, _ body: [(UInt32, UInt32)], query: Bool) {
    let batch = [(57, id)] + body + [(59, query ? 1 : 0)]
    view.openURLCommand(batch[...], in: allowed)
  }
  func drain() {
    var done = false
    DispatchQueue.main.async { done = true }
    while !done { RunLoop.main.run(mode: .default, before: .distantFuture) }
  }
  send(7, url, query: true)
  send(8, words("exact3:///own"), query: true)
  send(9, words("other:1"), query: true)
  send(10, words("other:1"), query: false)
  expect(view.replies.isEmpty, "reentrant result")
  drain()
  expect(
    view.replies == ["7 available", "8 unavailable", "9 unavailable", "10 failed"], "scheme policy")
  expect(
    app.queries.map(\.absoluteString) == ["sms:1"] && app.opened.count == 2, "query side effects")
  app.installed = false
  send(7, url, query: false)
  drain()
  expect(view.replies.count == 4 && app.opened.count == 3, "wait for UIKit")
  app.completion?(false)
  send(7, url, query: true)
  send(11, url, query: false)
  app.completion?(true)
  drain()
  expect(view.replies.suffix(3) == ["7 failed", "7 unavailable", "11 opened"], "handoff results")
  send(12, url, query: false)
  view.generation += 1
  app.completion?(true)
  send(13, url, query: true)
  view.session = 2
  drain()
  expect(view.replies.count == 7, "retired receiver")
  return passed
}

exit(MainActor.assumeIsolated { checkOpenURL() } ? 0 : 1)
