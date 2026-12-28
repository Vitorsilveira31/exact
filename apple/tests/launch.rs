//! A module that ran at launch reaches the first window. A macOS `swiftc` runs the hook,
//! the module host and the window's own setup against stand-ins for the UIKit types.
#![cfg(target_os = "macos")]

mod screen;
use screen::compile_and_run;

const APP: &str = include_str!("../swift/App.swift");
const HOOK: &str = include_str!("../native-views/ModuleLaunch.swift");
const HOST: &str = include_str!("../native-views/NativeProviders.swift");
const TASKS: &str = concat!(
    include_str!("../background/ModuleTasks.swift"),
    include_str!("../background/BackgroundWake.swift"),
);
const WAKES: &str =
    include_str!("../../modules/packages/background/swift/ExactBackgroundStore.swift");

const UIKIT: &str = r#"
@MainActor class UIResponder: NSObject {}
class UIView: UIResponder {}
class UIViewController: UIResponder {}
final class SessionView: UIView {}
final class AppDelegate: UIResponder { var hearsReminders = false }
@MainActor func receiveReminderTaps(_ app: AppDelegate) { app.hearsReminders = true }
@MainActor final class UIApplication {
  struct LaunchOptionsKey: Hashable {}
  static let shared = UIApplication()
  var delegate: AppDelegate?
}
@MainActor class ExactModuleContext {
  var isLive: (@Sendable () -> Bool)?
  weak var displayView: AnyObject?
  func close() {}
}
@MainActor class ExactModule {
  let context: ExactModuleContext
  required init(context: ExactModuleContext) { self.context = context }
  func destroy() {}
}
@MainActor class ExactNativeInstance {
  func commandReply(_: String, args: [String: Any]) throws -> Data { Data() }
}
final class Recorder: ExactModule { var launches = 0 }
@MainActor func recorder(_ host: AppModuleHost?) -> Recorder? {
  host?.module(Recorder.self) as? Recorder
}
@MainActor func launchAppModules(_ host: AppModuleHost) { recorder(host)?.launches += 1 }
func installAppTransport(_: UIViewController, _: SessionView) {}
func installIbexCarrier(_: UIViewController, _: SessionView) {}
func followPage(_: UIViewController, _: SessionView) {}
func followPlacedWidgets(_: SessionView) {}
func followWatchState(_: SessionView) {}

@main struct Check {
  @MainActor static func main() {
    func check<T: Equatable>(_ got: T, _ wanted: T, line: UInt = #line) {
      guard got != wanted else { return }
      print("line \(line): got \(got), wanted \(wanted)")
      exit(1)
    }
    let app = UIApplication.shared
    let delegate = AppDelegate()
    app.delegate = delegate
    check(delegate.application(app, willFinishLaunchingWithOptions: nil), true)
    check(delegate.hearsReminders, true)
    let launched = recorder(AppModuleHost.attached(to: delegate))
    check(launched?.launches, 1)
    let (screen, first, second) = (UIViewController(), SessionView(), SessionView())
    screen.mount(first)
    screen.mount(second)
    check(AppModuleHost.attached(to: delegate) == nil, true)
    check(recorder(AppModuleHost.attached(to: first)) === launched, true)
    check(AppModuleHost.attached(to: second) == nil, true)
  }
}
"#;

/// The part of `App.swift` that prepares a new session, and its default for an app without the hook.
fn window(app: &str) -> String {
    let (_, rest) = app
        .split_once("installAppTransport(self, session)\n")
        .unwrap();
    let (setup, _) = rest.split_once("#if !RESIDENT").unwrap();
    let default = (app.lines())
        .find(|line| line.contains("private func adoptLaunchedModules("))
        .unwrap();
    format!("extension UIViewController {{\n  func mount(_ session: SessionView) {{\n{setup}  }}\n}}\n{default}\n")
}

fn run(tag: &str, app: &str, hook: &str) -> std::process::Output {
    let app = format!("import Foundation\n{}{UIKIT}", window(app));
    let hook = hook.replacen("import UIKit", "import Foundation", 1);
    compile_and_run(
        tag,
        &[
            ("App.swift", &app),
            ("ModuleLaunch.swift", &hook),
            ("NativeProviders.swift", HOST),
        ],
        &["-parse-as-library"],
    )
}

#[test]
fn the_first_window_takes_the_module_that_ran_at_launch() {
    let output = run("launch", APP, HOOK);
    let log = String::from_utf8_lossy(&output.stdout);
    assert!(output.status.success(), "{log}");
}

#[test]
fn seeded_launches_are_refused() {
    let call = "adoptLaunchedModules(self, session)";
    let launch = "launchAppModules(AppModuleHost.owned(by: self))";
    assert_eq!(APP.matches(call).count(), 1);
    assert_eq!(HOOK.matches(launch).count(), 1);
    let taps = "receiveReminderTaps(self)";
    assert_eq!(HOOK.matches(taps).count(), 1);
    for (tag, app, hook) in [
        ("launch-kept", APP.replace(call, ""), HOOK.into()),
        ("launch-idle", APP.into(), HOOK.replace(launch, "")),
        ("launch-deaf", APP.into(), HOOK.replace(taps, "")),
    ] {
        assert!(!run(tag, &app, &hook).status.success(), "{tag}");
    }
}

/// Stand-ins for a module host, UIKit's background time and the store that a run never reads.
const RUNS: &str = r#"
import Foundation
final class ModuleContext { var backgroundTask: (@MainActor (String) async -> Bool)? }
final class Module { let context = ModuleContext() }
final class AppDelegate {}
@MainActor final class AppModuleHost {
  static let module = Module()
  static func owned(by _: AppDelegate) -> AppModuleHost { AppModuleHost() }
  func forEachModule(_ visit: (Module) -> Void) { visit(Self.module) }
}
struct UIBackgroundTaskIdentifier: Equatable {
  var raw: Int
  static let invalid = UIBackgroundTaskIdentifier(raw: 0)
}
@MainActor final class UIApplication {
  static let shared = UIApplication()
  var open: [Int: () -> Void] = [:]
  var last = 0
  func beginBackgroundTask(withName _: String, expirationHandler end: @escaping () -> Void)
    -> UIBackgroundTaskIdentifier
  {
    last += 1
    open[last] = end
    return .init(raw: last)
  }
  func endBackgroundTask(_ id: UIBackgroundTaskIdentifier) {
    if open.removeValue(forKey: id.raw) == nil { fail("the time of a run ended twice") }
  }
}
enum ExactBackgroundHandlerOutcome { case done, retry }
public enum ExactBackgroundCancelReason { case osExpiration }
struct ExactBackgroundRegistration {
  struct Request { var taskId = "", accountId = "" }
  var request = Request(), accountPartitionEpoch: UInt64 = 0, token = ""
}
protocol ExactBackgroundRegistrationStore: Sendable {
  func exclusive<T>(_ body: () throws -> T) rethrows -> T
  func loadAccountEpoch(accountId: String) throws -> UInt64
  func load(taskId: String) throws -> ExactBackgroundRegistration?
}
typealias ExactBackgroundRunHandler =
  @Sendable (String, ExactBackgroundWakeContext) -> ExactBackgroundHandlerOutcome

func fail(_ why: String) -> Never { print(why); exit(1) }
final class Seen: @unchecked Sendable {
  private let lock = NSLock()
  private var (running, runs) = (0, 0)
  func enter() {
    let alone = lock.withLock { running += 1; runs += 1; return running == 1 }
    if !alone || Thread.isMainThread { fail("two runs at once, or one on the main thread") }
  }
  func leave() { lock.withLock { running -= 1 } }
  var count: Int { lock.withLock { runs } }
}

@main struct Check {
  @MainActor static func main() async {
    DispatchQueue.global().asyncAfter(deadline: .now() + 20) { fail("a run never ended") }
    let (seen, app) = (Seen(), UIApplication.shared)
    exactServeModuleTasks(
      AppDelegate(), ["nights": "keepNights", "failing": "fails", "slow": "waits"]
    ) { handler, wake in
      seen.enter()
      defer { seen.leave() }
      guard wake.isAuthorized else { fail("a run began without authority") }
      if handler == "waits" {
        let ended = DispatchSemaphore(value: 0)
        wake.onExpire { ended.signal() }
        ended.wait()
      }
      usleep(20_000)
      return handler == "fails" ? .retry : .done
    }
    guard let run = AppModuleHost.module.context.backgroundTask else { fail("no call") }
    guard await run("nights") else { fail("a finished run is not true") }
    if await run("failing") { fail("a run that failed is true") }
    if await run("other") { fail("a task that app.json lacks ran") }
    async let first = run("nights")
    async let second = run("nights")
    guard await first, await second, seen.count == 4 else { fail("a run was dropped") }
    // The system ends the run, then the app's own limit does.
    async let stopped = run("slow")
    while seen.count < 5 { await Task.yield() }
    for end in app.open.values { end() }
    if await stopped { fail("a run that lost its time is true") }
    if await run("slow") { fail("a run past the limit is true") }
    if !app.open.isEmpty { fail("a run kept its time") }
  }
}
"#;

fn run_tasks(tag: &str, tasks: &str) -> std::process::Output {
    let tasks: String = tasks
        .split_inclusive('\n')
        .filter(|line| !line.starts_with("import "))
        .collect();
    let tasks = tasks.replacen("wakeSeconds = 30.0", "wakeSeconds = 0.5", 1);
    let at = WAKES.find("/// Implicit invocation authority").unwrap();
    let source = format!("{RUNS}{}{tasks}", &WAKES[at..]);
    compile_and_run(tag, &[("Runs.swift", &source)], &["-parse-as-library"])
}

#[test]
fn a_module_runs_a_declared_task_of_the_app_within_its_time() {
    let output = run_tasks("tasks", TASKS);
    let log = String::from_utf8_lossy(&output.stdout);
    assert!(output.status.success(), "{log}");
}

#[test]
fn seeded_module_runs_are_refused() {
    let edits = [
        ("together", ", qos: .utility)", ", attributes: .concurrent)"),
        (
            "endless",
            "DispatchWorkItem { wake.expire() }",
            "DispatchWorkItem {}",
        ),
        ("kept", "defer { end() }", ""),
        ("late", " && wake.isAuthorized)", ")"),
    ];
    std::thread::scope(|scope| {
        for (tag, from, to) in edits {
            assert_eq!(TASKS.matches(from).count(), 1, "{tag}");
            let seeded = TASKS.replace(from, to);
            scope.spawn(move || assert!(!run_tasks(tag, &seeded).status.success(), "{tag}"));
        }
    });
}

const SLEEP: &str =
    include_str!("../tool/tests/fixtures/sleep-probe/modules/sleep/ios/Sleep.swift");

/// Stand-ins for UIKit, HealthKit and the module host.
const PHONE: &str = r#"
import Foundation
@MainActor final class Phone {
  enum State { case inactive, active, background }
  var applicationState = State.inactive
  var (observed, enabled, locked) = (0, 0, false)
  var query: HKObserverQuery?
  var events: [String] = []
  var kept: [String: String] = [:]
  var counts: [String: Int] = [:]
  func set(_ value: String, forKey key: String) { kept[key] = value }
  func set(_ value: Int, forKey key: String) { counts[key] = value }
  func string(forKey key: String) -> String? { kept[key] }
  func integer(forKey key: String) -> Int { counts[key] ?? 0 }
}
@MainActor let phone = Phone()
final class HKHealthStore: Sendable {
  @MainActor func execute(_ query: HKObserverQuery) {
    phone.observed += 1
    phone.query = query
  }
  func stop(_: HKObserverQuery) {}
  @MainActor func enableBackgroundDelivery(
    for _: HKCategoryType, frequency _: Frequency, withCompletion _: (Bool, Error?) -> Void
  ) { phone.enabled += 1 }
  func requestAuthorization(toShare _: [Int], read _: [HKCategoryType]) async throws {}
  enum Frequency { case immediate }
}
struct HKCategoryType: Sendable {
  enum Name { case sleepAnalysis }
  init(_: Name) {}
}
final class HKObserverQuery {
  typealias Handler = @Sendable (HKObserverQuery, @escaping @Sendable () -> Void, Error?) -> Void
  let handler: Handler
  init(sampleType _: HKCategoryType, predicate _: NSPredicate?, updateHandler: @escaping Handler) {
    handler = updateHandler
  }
}
enum HKQuery {
  static func predicateForSamples(withStart _: Date, end _: Date?) -> Int { 0 }
}
struct HKSampleQueryDescriptor {
  enum Predicate { case categorySample(type: HKCategoryType, predicate: Int) }
  init(predicates _: [Predicate], sortDescriptors _: [Int]) {}
  @MainActor func result(for _: HKHealthStore) async throws -> [(startDate: Date, endDate: Date)] {
    if phone.locked { throw CocoaError(.fileReadNoPermission) }
    return [(Date(timeIntervalSince1970: 0), Date(timeIntervalSince1970: 60))]
  }
}
@MainActor final class ModuleContext {
  func runBackgroundTask(_ id: String) async -> Bool {
    await Task.yield()
    phone.events.append(id)
    return true
  }
}
@MainActor class ExactModule { let context = ModuleContext() }
struct CallContext {}
struct LocalSleep_AllowArgs {}
struct LocalSleep_SamplesArgs {}
struct LocalSleep_ShowArgs { let text: String }
struct LocalSleep_ShownArgs { let kept: Bool }

@main struct Check {
  @MainActor static func main() async throws {
    func check<T: Equatable>(_ got: T, _ wanted: T, line: UInt = #line) {
      guard got != wanted else { return }
      print("line \(line): got \(got), wanted \(wanted)")
      exit(1)
    }
    // Each process makes a new module but reads the same defaults.
    let launches: [(Phone.State, Int)] = [
      (.inactive, 0), (.background, 1), (.background, 2), (.inactive, 2), (.active, 2)
    ]
    for (index, (state, count)) in launches.enumerated() {
      phone.applicationState = state
      let module = SleepModule()
      module.launch()
      check([phone.observed, phone.enabled], [index + 1, index + 1])
      let shown = try await module.shown(context: CallContext(), args: .init(kept: true))
      check(shown, "No samples yet\nBackground launches: \(count)")
    }
    func deliver(_ error: Error? = nil) async -> [String] {
      phone.events = []
      phone.query!.handler(phone.query!, { Task { @MainActor in phone.events.append("answered") } }, error)
      try? await Task.sleep(nanoseconds: 50_000_000)
      return phone.events
    }
    check(await deliver(CocoaError(.fileReadNoPermission)), ["answered"])
    phone.locked = true
    check(await deliver(), ["answered"])
    check(phone.kept.isEmpty, true)
    phone.locked = false
    check(await deliver(), ["nights", "answered"])
    check(phone.kept["samples"]!.contains("60"), true)
  }
}
"#;

fn deliver(tag: &str, module: &str) -> std::process::Output {
    let module = &module[module.find("final class SleepModule").unwrap()..];
    let module = module
        .replace("UserDefaults.standard", "phone")
        .replace("UIApplication.shared", "phone");
    let source = format!("{PHONE}{module}");
    compile_and_run(tag, &[("Sleep.swift", &source)], &["-parse-as-library"])
}

#[test]
fn a_health_module_observes_in_each_launch_and_answers_every_delivery() {
    let output = deliver("sleep", SLEEP);
    let log = String::from_utf8_lossy(&output.stdout);
    assert!(output.status.success(), "{log}");
    let answer = "        defer { answer() }\n";
    let run = "        _ = await context.runBackgroundTask(\"nights\")\n";
    for text in [answer, run] {
        assert_eq!(SLEEP.matches(text).count(), 1);
    }
    let late = SLEEP
        .replace(answer, "")
        .replace(run, &format!("{run}        answer()\n"));
    assert!(!deliver("sleep-late", &late).status.success());
    let once = SLEEP.replacen("    observe()\n", "", 1);
    assert!(!deliver("sleep-once", &once).status.success());
}
