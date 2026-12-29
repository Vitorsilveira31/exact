import Foundation

private func measurements() {
  func measure(_ words: [String], _ offer: Float) -> ExactSceneMetrics {
    var bytes = [UInt8]()
    let runs = words.map { word in
      var run = ExactSceneMeasureRun()
      run.style.size = 16
      run.text_offset = UInt32(bytes.count)
      run.text_count = UInt32(word.utf8.count)
      bytes += word.utf8
      return run
    }
    var paragraph = ExactSceneMeasureParagraph()
    var result = ExactSceneMetrics(width: .nan, height: .nan, baseline: .nan)
    measureText(runs, runs.count, &paragraph, bytes, bytes.count, offer, &result)
    return result
  }
  let word = measure(["Workout"], .infinity).width
  let tagged = measure(["Workout" + String(UnicodeScalar(0xfdd1)!) + "en"], .infinity).width
  let narrow = measure(["Workout now"], -0.0)
  let pair = measure(["Workout", " now"], .infinity)
  let empty = measure([], 100)
  precondition(word > 0 && tagged == word && narrow.width == word)
  precondition(pair.width > word)
  for size in [empty, narrow, pair] {
    precondition(size.width.isFinite && size.height.isFinite && size.baseline.isFinite)
  }
  precondition(watchProgress(1_500_000) == 1)
}

/// Milliseconds since the check began. Only the check moves it.
nonisolated(unsafe) private var elapsed = 0.25
/// The device's clock can be wrong by some milliseconds.
nonisolated(unsafe) private var wrong = 0.0

@Sendable private func date() -> Date {
  Date(timeIntervalSince1970: 1_700_000_000 + (elapsed + wrong) / 1000)
}

private func snapshots() throws {
  let now = Date(timeIntervalSince1970: 1)
  let values = ["finished": "[8,12]"]
  let first = try WatchSnapshot.make(["finished": "[8]"], install: "a", after: 0, now: now)
  let last = WatchSnapshot.read(first, names: ["finished"])!
  let later = try WatchSnapshot.make(values, install: "a", after: last.revision + 2, now: now)
  let next = WatchSnapshot.read(later, names: ["finished"], after: last)!
  precondition(next.states == values && next.revision == last.revision + 3)
  precondition(WatchSnapshot.read(later, names: ["finished"], after: next) == nil)
  // Reopen the saved context after an interrupted turn or a receiver reinstall.
  let bytes = try PropertyListSerialization.data(
    fromPropertyList: next.inbox, format: .binary, options: 0)
  let saved = try PropertyListSerialization.propertyList(from: bytes, format: nil) as! [String: Any]
  precondition(WatchSnapshot.read(saved, names: ["finished"])?.states == values)
  let renamed = WatchSnapshot.read(saved, names: ["sets"])!
  precondition(renamed.states.isEmpty)
  let older = try WatchSnapshot.make(["sets": "[8]"], install: "a", after: 1, now: now)
  precondition(WatchSnapshot.read(older, names: ["sets"], after: renamed) == nil)
  let fresh = try WatchSnapshot.make(values, install: "b", after: 0, now: now)
  let reinstalled = WatchSnapshot.read(fresh, names: ["finished"], after: next)!
  precondition(reinstalled.revision == 1 && reinstalled.states == values)
  let reopened = WatchSnapshot.read(reinstalled.inbox, names: ["finished"])
  precondition(WatchSnapshot.read(later, names: ["finished"], after: reopened) == nil)

  var sender = WatchSender()
  let large = ["finished": String(repeating: "1", count: 65_536)]
  var sends = 0
  func send(_ states: [String: String]) throws {
    try sender.send(states, install: "b", previous: later) { context in
      precondition(WatchSnapshot.revision(context) == 1)
      sends += 1
    }
  }
  do {
    try send(large)
    preconditionFailure("Sent an oversized snapshot")
  } catch let error as WatchSnapshot.TooLarge {
    precondition(error.bytes > 65_536)
  }
  sender.reactivate()
  try send(large)
  try send(values)
  try send(values)
  precondition(sends == 1)
}

@main
enum Conformance {
  @MainActor static func main() async throws {
    measurements()
    try snapshots()
    let plan = URL(fileURLWithPath: CommandLine.arguments[1])
    let driver = WatchDriver(plan: plan, measure: measureText)
    let size = WatchSize(width: 184, height: 224, font: 17)
    let initial = try await driver.send(.size(size))!
    precondition(initial.items.map(\.title) == ["Laps: 0", "Add", "Reset"])
    let add = initial.items[1]
    let reset = initial.items[2]
    precondition(add.name == "Record lap" && add.enabled && !reset.enabled)
    precondition(add.frame.height == 44 && add.frame.minY >= initial.items[0].frame.maxY)
    // Watch buttons draw beyond the 44-point layout box. Keep their edges apart.
    precondition(reset.frame.minY >= add.frame.maxY + 16)
    let idle = try await driver.send(.shown(initial.ack))
    precondition(idle == nil)
    let untimed = await driver.due()
    precondition(untimed.wait == .infinity && untimed.haptics.isEmpty)
    let disabled = try await driver.send(.press(reset.target!))
    precondition(disabled == nil)
    var stale = add.target!
    stale.generation &+= 1
    let ignored = try await driver.send(.press(stale))
    precondition(ignored == nil)
    let next = try await driver.send(.press(add.target!))!
    precondition(next.items.map(\.title) == ["Laps: 1", "Add", "Reset"])
    precondition(next.items[2].enabled)
    let withheld = try await driver.send(.size(WatchSize(width: 202, height: 246, font: 20)))
    precondition(withheld == nil)
    let resized = try await driver.send(.shown(next.ack))!
    precondition(resized.items[1].frame.width > add.frame.width)
    precondition(resized.items[0].title == "Laps: 1")
    _ = try await driver.send(.shown(resized.ack))
    let last = try await driver.send(.press(resized.items[2].target!))!
    precondition(last.items[0].title == "Laps: 0" && !last.items[2].enabled)
    let styled = WatchDriver(
      plan: URL(fileURLWithPath: CommandLine.arguments[2]), measure: measureText)
    let sets = try await styled.send(.size(size))!
    precondition(sets.items.count == 4)
    precondition(sets.items[3].symbol == "heart.fill" && sets.items[3].colour == 0xff77_00ff)
    precondition(sets.items[0].weight == 700 && sets.items[0].colour == 0xff77_00ff)
    precondition(sets.items[1].progress == 0.25)
    _ = try await styled.send(.shown(sets.ack))
    let more = try await styled.send(.press(sets.items[2].target!))!
    precondition(more.items[1].progress == 0.5)
    // An app that opens knows the time, so its first timer can end at a Unix time.
    let alarm = WatchDriver(
      plan: URL(fileURLWithPath: CommandLine.arguments[4]), measure: measureText,
      clock: { elapsed }, date: date)
    _ = try await alarm.send(.size(size))
    var due = await alarm.due()
    precondition(due.wait == 30_000)
    // The phone switches the alarm off a second too late.
    elapsed += 31_000
    _ = try await alarm.send(.state(["on": "0"]))
    due = await alarm.due()
    precondition(due.wait == .infinity && due.haptics == [7])
    let workout = WatchDriver(
      plan: URL(fileURLWithPath: CommandLine.arguments[3]), measure: measureText,
      clock: { elapsed }, date: date)
    var played: [WatchCue] = []
    var cues = WatchCues { played.append($0) }
    cues.active = true
    func send(_ event: WatchEvent) async throws -> WatchFrame? {
      guard let frame = try await workout.send(event) else { return nil }
      _ = try await workout.send(.shown(frame.ack))
      return frame
    }
    let first = try await send(.size(size))!
    precondition(first.items.map(\.title) == ["Set 1 · 8 reps", "Done", "Restart"])
    precondition(first.items[1].enabled && !first.items[2].enabled)
    elapsed += 5_000.1
    let resting = try await send(.press(first.items[1].target!))!
    precondition(resting.items.map(\.title) == ["Rest 60 s", "Skip rest", "Restart"])
    due = await workout.due()
    precondition(due.wait == 1000 && due.haptics.isEmpty)
    let second = try await send(.press(resting.items[1].target!))!
    precondition(second.items.map(\.title) == ["Set 2 · 12 reps", "Done", "Restart"])
    due = await workout.due()
    cues.add(due.haptics)
    precondition(due.wait == .infinity && played.isEmpty)
    let complete = try await send(.press(second.items[1].target!))!
    precondition(complete.items[0].title == "Complete" && !complete.items[1].enabled)
    let restarted = try await send(.press(complete.items[2].target!))!
    precondition(restarted.items[0].title == first.items[0].title)

    // The rest ends at its Unix time with one haptic.
    _ = try await send(.press(restarted.items[1].target!))!
    elapsed += 1_001
    let ticked = try await send(.wake)!
    precondition(ticked.items[0].title == "Rest 59 s")
    elapsed += 61_000
    wrong = -4_750
    let corrected = try await send(.wake)!
    precondition(corrected.items[0].title == "Rest 3 s")
    // The ticks keep their beat: 62,001 ms into the rest, the next one is due at 63,000.
    due = await workout.due()
    precondition(due.wait == 999 && due.haptics.isEmpty)
    // The corrected clock passed the end 250 ms ago. The first tick after it ends the rest.
    elapsed += 2_999
    // A late press on "Skip rest" finds the rest ended. It leaves the next set alone.
    let ended = try await send(.press(corrected.items[1].target!))!
    precondition(ended.items[0].title == "Set 2 · 12 reps")
    due = await workout.due()
    precondition(due.wait == .infinity)
    // The app is in the background. The watch plays the cue once, when the app is active again.
    cues.active = false
    cues.add(due.haptics)
    precondition(played.isEmpty)
    cues.active = true
    cues.add(await workout.due().haptics)
    precondition(played == [.success])
    _ = try await send(.press(ended.items[2].target!))!

    // The phone's routine shows at once. A workout under way keeps its own. The watch
    // ignores a value of another type and a state that its own actions write.
    let sent = try await send(.state(["routine": "[20,30]", "later": "1"]))!
    precondition(sent.items[0].title == "Set 1 · 20 reps")
    let skipped = try await send(.state(["routine": "\"20\"", "step": "1"]))
    precondition(skipped == nil)
    _ = try await send(.press(sent.items[1].target!))!
    // The device's clock goes back five seconds, so the rest goes on.
    elapsed += 60_100
    wrong -= 5_000
    let resumed = try await send(.state(["routine": "[5]"]))!
    precondition(resumed.items[0].title == "Rest 5 s")
    // It goes back once more, so this skip is early and plays nothing.
    elapsed += 5_000
    wrong -= 5_000
    let running = try await send(.press(resumed.items[1].target!))!
    precondition(running.items[0].title == "Set 2 · 30 reps")
    due = await workout.due()
    precondition(due.haptics.isEmpty)
    let renewed = try await send(.press(running.items[2].target!))!
    precondition(renewed.items[0].title == "Set 1 · 5 reps")
    print(
      "watch counter, styled list and progress, offline workout, timed rest and phone state passed")
  }
}
