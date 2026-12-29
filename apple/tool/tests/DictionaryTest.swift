import Foundation
import Synchronization

private let searched = Mutex<[String]>([])
private let started = AsyncStream<Void>.makeStream()
private let finish = DispatchSemaphore(value: 0)

// swift-format-ignore: AlwaysUseLowerCamelCase
private func DCSCopyTextDefinition(
  _: DCSDictionary?, _ text: CFString, _: CFRange
) -> Unmanaged<CFString>? {
  let term = text as String
  searched.withLock { $0.append(term) }
  if term == "tide" {
    started.continuation.finish()
    finish.wait()
  }
  return Unmanaged.passUnretained(text)
}

@main struct Main {
  static func main() async {
    let dictionaries = Dictionaries()
    let running = Task { await dictionaries.has("tide") }
    for await _ in started.stream {}
    let stale = Task { await dictionaries.has("harbour") }
    let latest = Task { await dictionaries.has("ephemeral") }
    stale.cancel()
    finish.signal()
    let answers = await [running.value, stale.value, latest.value]
    precondition(answers == [true, false, true])
    precondition(Set(searched.withLock { $0 }) == ["tide", "ephemeral"])
  }
}
