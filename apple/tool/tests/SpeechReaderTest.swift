import AppKit
import Foundation
import os

struct SpeechUtteranceInfo: Sendable {
  let id: String
}

struct SpeechSynthesisEnd: Sendable, Equatable {
  let utterance: String
  let error: String?
}

struct SpeechSynthesisState: Equatable {
  let utterance: String
  let charIndex, charLength: Double
  let paused: Bool
}

struct SpeechSynthesisVoice: Sendable {
  let voiceURI, name, lang, quality: String
  let localService, `default`: Bool
}

enum ModuleCallError: Error {
  case invalidArgument(field: String, detail: String)
  case declaredRefusal(reason: String)
}

protocol AVSpeechSynthesizerDelegate {}
struct AVSpeechSynthesisVoice {
  static let unblock = DispatchSemaphore(value: 0)
  static let releaseHead = DispatchSemaphore(value: 0)
  static let started = AsyncStream<Void>.makeStream()
  enum Quality { case premium, enhanced }
  let identifier = "tea"
  let name = "Tea"
  let language = "ja-JP"
  let quality = Quality.premium
  static let installed = OSAllocatedUnfairLock(initialState: true)
  static func speechVoices() -> [Self] {
    precondition(!Thread.isMainThread)
    return [Self(identifier: "tea")].compactMap { $0 }
  }
  init?(identifier: String) {
    guard Self.installed.withLock({ $0 }) && identifier == self.identifier else { return nil }
  }
  init?(language: String?) {
    guard let language else { return }
    if language == "missing" { return nil }
    if language.hasPrefix("head") {
      Self.started.continuation.yield()
      Self.releaseHead.wait()
      if language == "head-missing" { return nil }
    }
    if language == "blocked" {
      Self.started.continuation.yield()
      Self.unblock.wait()
    }
  }
}

class AVSpeechUtterance {
  var voice: AVSpeechSynthesisVoice?
  var rate: Float = 0.5
  let speechString: String
  init(string: String) { speechString = string }
}

class AVSpeechSynthesizer {
  static let availableVoicesDidChangeNotification = Notification.Name("voices")
  enum Boundary { case immediate }
  weak var delegate: SpeechReader?
  var spoken = [AVSpeechUtterance]()
  func speak(_ utterance: AVSpeechUtterance) { spoken.append(utterance) }
  var isPaused = false
  var accepts = true
  func pauseSpeaking(at: Boundary) -> Bool {
    isPaused = accepts
    return accepts
  }
  func continueSpeaking() -> Bool {
    if accepts { isPaused = false }
    return accepts
  }
  func stopSpeaking(at: Boundary) {}
}

@main
struct ReadAlong {
  @MainActor static func main() async throws {
    DispatchQueue.main.asyncAfter(deadline: .now() + 10) {
      print("Speech request did not retire")
      exit(1)
    }
    precondition(SpeechReader.activation == NSApplication.didBecomeActiveNotification)
    let reader = SpeechReader()
    var states = reader.states().makeAsyncIterator()
    let idle = await states.next()!
    precondition(idle.utterance.isEmpty)
    var lookups = AVSpeechSynthesisVoice.started.stream.makeAsyncIterator()
    let stalled = Task { try await reader.speak("stalled", lang: "blocked") }
    await lookups.next()
    let first = try await reader.speak("🍵を飲む", lang: "ja-JP")
    guard case .failure(is CancellationError) = await stalled.result else { fatalError() }
    let voice = reader.output
    precondition(voice.spoken.count == 1)
    AVSpeechSynthesisVoice.unblock.signal()
    let old = voice.spoken[0]
    func range(_ u: AVSpeechUtterance, _ start: Int, _ length: Int) {
      reader.speechSynthesizer(
        voice, willSpeakRangeOfSpeechString: NSRange(location: start, length: length), utterance: u)
    }
    func check(_ id: String = "", _ start: Double = 0, _ length: Double = 0, paused: Bool = false)
      async
    {
      await withCheckedContinuation { done in DispatchQueue.main.async { done.resume() } }
      var sample = reader.states().makeAsyncIterator()
      let state = await sample.next()
      precondition(
        state
          == SpeechSynthesisState(
            utterance: id, charIndex: start, charLength: length, paused: paused))
    }
    await check()
    reader.speechSynthesizer(voice, didStart: old)
    range(old, 2, 1)
    range(old, 0, 1)
    range(old, 1, 2)
    range(old, 4, 2)
    await check(first.id, 2, 1)
    precondition(reader.control(first.id, pause: true))
    reader.speechSynthesizer(voice, didPause: old)
    await check(first.id, 2, 1, paused: true)
    for uri in ["missing", ""] {
      do {
        _ = try await reader.speak("B", lang: "missing", uri: uri)
        fatalError("Accepted an unavailable replacement")
      } catch is ModuleCallError {}
      await check(first.id, 2, 1, paused: true)
    }
    let next = try await reader.speak("本を読む", lang: "ja-JP")
    precondition(next.id != first.id)
    precondition(!voice.isPaused && !reader.control(first.id, pause: false))
    let current = voice.spoken[1]
    reader.speechSynthesizer(voice, didStart: current)
    range(current, 3, 1)
    reader.speechSynthesizer(voice, didPause: old)
    range(old, 0, 2)
    reader.speechSynthesizer(voice, didFinish: old)
    reader.speechSynthesizer(voice, didCancel: old)
    await check(next.id, 3, 1)
    reader.speechSynthesizer(voice, didFinish: current)
    range(current, 1, 1)
    await check()
    _ = try await reader.speak("🍵", lang: "ja-JP")
    reader.stop()
    range(voice.spoken[2], 0, 2)
    await check()
    do {
      _ = try await reader.speak("🍵", lang: "missing")
      fatalError("Accepted a missing voice")
    } catch ModuleCallError.declaredRefusal {
      await check()
      precondition(voice.spoken.count == 3)
    }

    let pending = Task { try await reader.speak("pending", lang: "blocked") }
    await lookups.next()
    await check()
    pending.cancel()
    guard case .failure(is CancellationError) = await pending.result else { fatalError() }
    await check()
    AVSpeechSynthesisVoice.unblock.signal()
    let a = try await reader.speak("A", lang: "en")
    let one = voice.spoken.last!
    reader.speechSynthesizer(voice, didStart: one)
    range(one, 0, 1)
    let b = try await reader.speak("B", lang: "en", queue: true)
    let two = voice.spoken.last!
    precondition(two !== one)
    await check(a.id, 0, 1)
    voice.accepts = false
    precondition(!reader.control(a.id, pause: true))
    await check(a.id, 0, 1)
    voice.accepts = true
    precondition(!reader.control(b.id, pause: true))
    precondition(reader.control(a.id, pause: true))
    await check(a.id, 0, 1)
    reader.speechSynthesizer(voice, didPause: one)
    await check(a.id, 0, 1, paused: true)
    precondition(reader.control(a.id, pause: false))
    await check(a.id, 0, 1, paused: true)
    reader.speechSynthesizer(voice, didContinue: one)
    await check(a.id, 0, 1)
    async let bEnd = reader.end(of: b.id)
    reader.speechSynthesizer(voice, didFinish: one)
    let finished = try await reader.end(of: a.id)
    precondition(finished.error == nil)
    await check(a.id, 0, 1)
    reader.speechSynthesizer(voice, didStart: two)
    await check(b.id)
    let c = try await reader.speak("C", lang: "en", queue: true)
    let three = voice.spoken.last!
    reader.stop()
    reader.speechSynthesizer(voice, didStart: three)
    reader.speechSynthesizer(voice, didFinish: two)
    await check()
    let interrupted = try await bEnd
    let skipped = try await reader.end(of: c.id)
    precondition(interrupted.error == "interrupted" && skipped.error == "canceled")
    reader.close()
    let stopped = await states.next()
    precondition(stopped == idle)
    let end = await states.next()
    precondition(end == nil)
    for outcome in ["head", "head-missing", "head-canceled"] {
      let pair = SpeechReader()
      let head = Task { try await pair.speak("A", lang: outcome) }
      await lookups.next()
      let tail = Task { try await pair.speak("B", lang: "en", queue: true) }
      await pair.waitForTail()
      precondition(pair.output.spoken.isEmpty, outcome)
      if outcome == "head-canceled" {
        head.cancel()
        guard case .failure(is CancellationError) = await head.result else { fatalError() }
        _ = try await tail.value
        AVSpeechSynthesisVoice.releaseHead.signal()
      } else {
        AVSpeechSynthesisVoice.releaseHead.signal()
        if outcome == "head-missing" {
          guard case .failure(ModuleCallError.declaredRefusal) = await head.result else {
            fatalError()
          }
        } else {
          _ = try await head.value
        }
        _ = try await tail.value
      }
      precondition(
        pair.output.spoken.map(\.speechString) == (outcome == "head" ? ["A", "B"] : ["B"]))
      pair.close()
    }
    let catalog = SpeechReader()
    precondition(catalog.watching == nil)
    var voices = catalog.voices().makeAsyncIterator()
    let empty = await voices.next()
    precondition(empty?.isEmpty == true)
    let choice = await voices.next()!.first!
    precondition(choice.voiceURI == "tea" && choice.default && choice.quality == "premium")
    for present in [false, true] {
      AVSpeechSynthesisVoice.installed.withLock { $0 = present }
      NotificationCenter.default.post(
        name: AVSpeechSynthesizer.availableVoicesDidChangeNotification, object: nil)
      let list = await voices.next()!
      precondition(list.count == (present ? 1 : 0))
      do {
        _ = try await catalog.speak("茶", lang: "ja-JP", uri: choice.voiceURI)
        precondition(present && catalog.output.spoken.count == 1)
      } catch ModuleCallError.invalidArgument {
        precondition(!present && catalog.output.spoken.isEmpty)
      }
    }
    precondition(catalog.watching != nil)
    catalog.close()
    precondition(catalog.watching == nil)
    try await endings()
    print("SpeechReader passed")
  }

  @MainActor static func endings() async throws {
    let reader = SpeechReader()
    let voice = reader.output
    func say(_ rate: Double? = nil) async throws -> (id: String, words: AVSpeechUtterance) {
      let info = try await reader.speak("明日は雨です", lang: "ja-JP", rate: rate)
      return (info.id, voice.spoken.last!)
    }
    // The call waits on the main queue before the next event is delivered there.
    func ask(_ id: String) async -> Task<SpeechSynthesisEnd, Error> {
      let answer = Task { try await reader.end(of: id) }
      await withCheckedContinuation { done in DispatchQueue.main.async { done.resume() } }
      return answer
    }
    func expect(_ answer: Task<SpeechSynthesisEnd, Error>, _ id: String, _ error: String?)
      async throws
    {
      let end = try await answer.value
      precondition(end == SpeechSynthesisEnd(utterance: id, error: error), "\(end)")
    }
    let first = try await say(0.6)
    reader.speechSynthesizer(voice, didStart: first.words)
    let replaced = await ask(first.id)
    let queued = try await reader.speak("queued", lang: "en", queue: true)
    let second = try await say()
    try await expect(ask(queued.id), queued.id, "canceled")
    try await expect(replaced, first.id, "interrupted")
    precondition(first.words.rate < 0.1 && second.words.rate == 0.5)
    reader.speechSynthesizer(voice, didCancel: first.words)
    let both = [await ask(second.id), await ask(second.id)]
    reader.speechSynthesizer(voice, didStart: second.words)
    reader.speechSynthesizer(voice, didFinish: second.words)
    reader.speechSynthesizer(voice, didCancel: second.words)
    for answer in both { try await expect(answer, second.id, nil) }
    try await expect(ask(second.id), second.id, nil)
    try await expect(ask(first.id), first.id, "interrupted")

    let waiting = try await say(1)
    precondition(waiting.words.rate == 0.5)
    reader.stop()
    try await expect(ask(waiting.id), waiting.id, "canceled")
    let count = voice.spoken.count
    for rate in [0, 0.09, 10.1, .nan] {
      do {
        _ = try await say(rate)
        fatalError("Accepted the rate \(rate)")
      } catch ModuleCallError.declaredRefusal {}
    }
    precondition(voice.spoken.count == count)
    var rates = [Float]()
    for rate in [0.1, 0.6, 0.8, 1, 1.6, 3, 10] { rates.append(try await say(rate).words.rate) }
    precondition(rates == rates.sorted() && Set(rates).count == rates.count, "\(rates)")
    precondition(rates.first == 0 && rates.last == 1 && abs(rates[4] - 0.6) < 0.001, "\(rates)")

    var ids = [String]()
    for _ in 0..<33 {
      ids.append(try await reader.speak("queued", lang: "en", queue: true).id)
    }
    reader.stop()
    guard case .failure(ModuleCallError.declaredRefusal) = await ask(ids[0]).result else {
      fatalError("Kept the oldest queued utterance")
    }
    for id in ids.dropFirst() { try await expect(ask(id), id, "canceled") }

    let last = try await say()
    for _ in 0..<32 { _ = try await say() }
    try await expect(ask(last.id), last.id, "canceled")
    let open = try await say()
    guard case .failure(ModuleCallError.declaredRefusal) = await ask(last.id).result else {
      fatalError("Kept every utterance")
    }
    let answer = await ask(open.id)
    reader.close()
    try await expect(answer, open.id, "canceled")
  }
}

extension SpeechReader {
  func waitForTail() async {
    while voice.spoken.isEmpty && loading.last?.request.selected == nil { await Task.yield() }
  }

  var watching: NSObjectProtocol? { observer }
  var output: AVSpeechSynthesizer { voice }
}
