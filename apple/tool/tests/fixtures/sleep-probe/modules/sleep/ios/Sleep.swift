import ExactAppModules
import ExactModules
import HealthKit
import UIKit

final class SleepModule: ExactModule {
  private let health = HKHealthStore()
  private let sleep = HKCategoryType(.sleepAnalysis)
  private let launchesKey = "backgroundLaunches"
  private var observer: HKObserverQuery?

  /// Runs at every launch, even when HealthKit starts the app without a window.
  func launch() {
    // UIKit can report .background for `simctl launch` without a HealthKit delivery.
    if UIApplication.shared.applicationState == .background {
      let defaults = UserDefaults.standard
      defaults.set(defaults.integer(forKey: launchesKey) + 1, forKey: launchesKey)
    }
    observe()
  }

  func allow(context: CallContext, args: LocalSleep_AllowArgs) async throws -> Bool {
    try await health.requestAuthorization(toShare: [], read: [sleep])
    observe()
    return true
  }

  func samples(context: CallContext, args: LocalSleep_SamplesArgs) async throws -> String {
    UserDefaults.standard.string(forKey: "samples") ?? "[]"
  }

  func show(context: CallContext, args: LocalSleep_ShowArgs) async throws -> Bool {
    UserDefaults.standard.set(args.text, forKey: "shown")
    return true
  }

  func shown(context: CallContext, args: LocalSleep_ShownArgs) async throws -> String {
    let defaults = UserDefaults.standard
    let latest = defaults.string(forKey: "shown") ?? "No samples yet"
    return "\(latest)\nBackground launches: \(defaults.integer(forKey: launchesKey))"
  }

  private func observe() {
    if let observer { health.stop(observer) }
    let (health, sleep, context) = (health, sleep, context)
    let query = HKObserverQuery(sampleType: sleep, predicate: nil) { _, answer, error in
      // HealthKit takes the answer on any thread.
      nonisolated(unsafe) let answer = answer
      Task { @MainActor in
        // HealthKit stops waking an app that leaves its deliveries unanswered.
        defer { answer() }
        guard error == nil, let kept = try? await read(sleep, from: health) else { return }
        UserDefaults.standard.set(kept, forKey: "samples")
        _ = await context.runBackgroundTask("nights")
      }
    }
    health.execute(query)
    health.enableBackgroundDelivery(for: sleep, frequency: .immediate) { _, _ in }
    observer = query
  }
}

/// The samples of the last day as JSON for `app.ts`.
@MainActor
private func read(_ sleep: HKCategoryType, from health: HKHealthStore) async throws -> String {
  let day = HKQuery.predicateForSamples(withStart: .now.addingTimeInterval(-86_400), end: nil)
  let found = try await HKSampleQueryDescriptor(
    predicates: [.categorySample(type: sleep, predicate: day)], sortDescriptors: []
  ).result(for: health)
  let rows = found.map {
    ["start": $0.startDate.timeIntervalSince1970, "end": $0.endDate.timeIntervalSince1970]
  }
  return String(decoding: try JSONSerialization.data(withJSONObject: rows), as: UTF8.self)
}
