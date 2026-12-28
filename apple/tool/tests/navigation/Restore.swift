import Foundation

@MainActor final class ReaderScene {
  let interval = RestorationInterval()
  var calls = [String]()
  var page = "Loading"

  func enter(_ ticket: UInt64) {
    interval.enter(ticket, extend: { calls.append("extend") }) { [weak self] in
      guard let self else { return }
      calls.append(page)
    }
  }
}

@main struct CheckRestoration {
  @MainActor static func main() {
    let a = ReaderScene()
    let b = ReaderScene()
    a.enter(1)
    precondition(a.calls.isEmpty)
    a.interval.prepareForReturn()
    b.interval.prepareForReturn()
    a.enter(1)
    b.enter(2)
    b.page = "Failed"
    b.interval.applied(0)
    precondition(b.calls == ["extend", "Failed"] && a.calls == ["extend"])
    a.interval.applied(1)
    a.page = "Paragraph 42"
    a.interval.applied(0)
    a.interval.applied(0)
    precondition(a.calls == ["extend", "Paragraph 42"])
    a.interval.prepareForReturn()
    a.enter(0)
    a.interval.prepareForReturn()
    a.enter(3)
    a.interval.prepareForReturn()
    a.page = "Loading"
    a.enter(4)
    precondition(a.calls.count == 5)
    let limit = Date(timeIntervalSinceNow: 5)
    while a.interval.waiting && Date() < limit {
      _ = RunLoop.main.run(mode: .default, before: limit)
    }
    precondition(a.calls.last == "Loading")
    a.page = "Paragraph 12"
    a.interval.applied(0)
    precondition(a.calls.count == 6)
  }
}
