import Foundation

@MainActor final class CallContext {
  var live = true
  /// Runs once, after a check that the call passed.
  var afterCheck: (() -> Void)?
}

enum ModuleCallError: Error {
  case busy(resource: String)
  case cancelled
}

@MainActor struct ExactModuleContext {
  let anchor: AnyObject?
  func sdk(_ call: CallContext) throws -> Self {
    guard call.live, !Task.isCancelled else { throw ModuleCallError.cancelled }
    let action = call.afterCheck
    call.afterCheck = nil
    action?()
    return self
  }
}

let shareNames = ["article", "", ""]

@main struct ShareClaimTest {
  @MainActor static func main() async throws {
    let inbox = try ShareInbox.shared(shareGroup)
    let record = "\0https://example.org/story\0\0"
    try inbox.save(record)
    try inbox.save(record)
    let screen = ScreenController()
    func launch(refuse: Bool = false) async -> SessionView {
      let view = SessionView()
      screen.soleSession = view
      view.refuse = refuse
      await receiveSharedText(screen, foreground: true)?.value
      return view
    }
    func id(_ view: SessionView) -> String {
      precondition(view.opened.count == 1)
      let url = view.opened[0]
      precondition(url.hasPrefix("/inbox?article=https%3A%2F%2Fexample.org%2Fstory&shareId="))
      let id = String(url.suffix(36))
      precondition(UUID(uuidString: id) != nil)
      return id
    }
    let rejected = await launch(refuse: true)
    let before = await launch()
    let files = try inbox.pending()
    precondition(files.count == 2, "opening a route lost an unsaved share")
    let first = id(before)
    let after = await launch()
    var rows = Set([id(after)])
    let retry = await launch()
    rows.insert(id(retry))
    precondition(rows == [first])
    precondition(receiveSharedText(screen, foreground: true) == nil, "read an active claim again")
    func acknowledge(_ view: SessionView, _ value: String, _ expected: Bool) async throws {
      let context = ExactModuleContext(anchor: view)
      let removed = try await context.acknowledgeShare(value, for: CallContext())
      precondition(removed == expected)
    }
    try await acknowledge(rejected, first, false)
    let next = files.map(\.lastPathComponent).sorted().last!
    try await acknowledge(retry, String(next.dropLast(4).suffix(36)), false)
    try await acknowledge(retry, first, true)
    try await acknowledge(retry, first, false)
    let second = await launch()
    precondition(id(second) != first)
    try await acknowledge(second, first, false)
    try await acknowledge(second, id(second), true)
    let empty = try inbox.pending().isEmpty
    precondition(empty)

    // The app asks for each share after the first in the same visit.
    func openNext(_ view: SessionView?) async throws -> Bool? {
      do {
        return try await ExactModuleContext(anchor: view).openNextShare(for: CallContext())
      } catch ModuleCallError.busy(resource: "share") { return nil }
    }
    func busy(_ view: SessionView?, _ reason: String) async throws {
      let count = view?.opened.count
      let result = try await openNext(view)
      precondition(result == nil && view?.opened.count == count, reason)
    }
    try await busy(nil, "a headless call reported an inbox result")
    func cancelled(_ view: SessionView) async {
      let count = view.opened.count
      for cancelsTask in [false, true] {
        let call = CallContext()
        call.afterCheck = {
          if cancelsTask { withUnsafeCurrentTask { $0?.cancel() } } else { call.live = false }
        }
        let result = await Task { @MainActor in
          try await ExactModuleContext(anchor: view).openNextShare(for: call)
        }.result
        guard case .failure(ModuleCallError.cancelled) = result else {
          fatalError("a call that ended during the read gave \(result)")
        }
        precondition(view.opened.count == count, "a call that ended opened a share")
      }
    }
    func article(_ view: SessionView) -> String {
      URLComponents(string: view.opened.last!)!.queryItems![0].value!
    }
    let stories = ["A", "B", "C"].map { "https://example.org/\($0)" }
    for story in stories { try inbox.save("\0\(story)\0\0") }
    let visit = await launch()
    let scene = visit.window!.windowScene!
    for (index, story) in stories.enumerated() {
      precondition(visit.opened.count == index + 1 && article(visit) == story)
      try await busy(visit, "a share opened over an unsaved one")
      scene.activationState = .background
      try await acknowledge(visit, String(visit.opened.last!.suffix(36)), true)
      let hidden = try await openNext(visit)
      precondition(hidden == (index < 2 ? nil : false), "wrong answer behind another app")
      scene.activationState = .foregroundActive
      await cancelled(visit)
      if index == 1 {
        visit.refuse = true
        try await busy(visit, "a refused share counted as open")
        visit.refuse = false
      }
      let more = try await openNext(visit)
      precondition(more == (index < 2), "the answer must tell whether a share opened")
    }
    precondition(visit.opened.count == stories.count)

    for story in stories { try inbox.save("\0\(story)\0\0") }
    let reader = await launch()
    let saved = String(reader.opened.last!.suffix(36))
    try await acknowledge(reader, saved, true)
    let firstRequest = Task { @MainActor in try await openNext(reader) }
    let secondRequest = Task { @MainActor in
      try await acknowledge(reader, saved, false)
      return try await openNext(reader)
    }
    let results = try await [firstRequest.value, secondRequest.value]
    precondition(
      results == [true, nil] || results == [nil, true], "expected one open and one busy")
    precondition(reader.opened.count == 2 && article(reader) == stories[1])

    try await acknowledge(reader, String(reader.opened.last!.suffix(36)), true)
    await receiveSharedText(screen, foreground: true)?.value
    precondition(
      reader.opened.count == 3 && article(reader) == stories[2],
      "foreground entry missed a share after acknowledgement")

    let backup = inbox.directory.deletingLastPathComponent().appendingPathComponent("backup")
    try FileManager.default.moveItem(at: inbox.directory, to: backup)
    try Data().write(to: inbox.directory)
    try await busy(reader, "an unsaved share must block Next even when the inbox is unavailable")
  }
}
