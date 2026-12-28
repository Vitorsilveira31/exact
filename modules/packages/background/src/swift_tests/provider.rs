//! Runs the calls of a page (`BackgroundProvider.swift`) over the adapter on macOS, through two
//! launches of an app, a wake without a window and the end of the schedule.

use super::*;

const PROVIDER: &str = include_str!("../../swift/BackgroundProvider.swift");

/// Boundary doubles for UIKit, the module SDK and the error of the system's scheduler.
const APP_DOUBLE: &str = r#"
@_exported import BackgroundTasks
import Foundation

extension BGTaskScheduler { public enum Error: Swift.Error { case unavailable } }
@MainActor public final class UIApplication {
  public static let shared = UIApplication()
  public var delegate: AnyObject?
}
@MainActor open class ExactModule { public init() {} }
"#;

const PROBE: &str = r#"
import BackgroundTasks
import ExactModules
import Foundation

final class State: @unchecked Sendable {
  var now: Int64 = 1_000_000
  var ran: [String] = []
  var retry: (@Sendable () -> Void)?
}
final class System: ExactBackgroundTaskScheduling, @unchecked Sendable {
  let state: State
  var due: [String: Int64] = [:]
  var refreshOff = false
  init(_ state: State) { self.state = state }
  func submit(_ request: BGTaskRequest) throws {
    if refreshOff { throw BGTaskScheduler.Error.unavailable }
    // The adapter counts from the clock of the machine. Whole minutes hide how long a call took.
    let minutes = (request.earliestBeginDate!.timeIntervalSinceNow / 60).rounded()
    due[request.identifier] = state.now + Int64(minutes) * 60_000
  }
  func cancel(taskRequestWithIdentifier identifier: String) { due[identifier] = nil }
}
struct Handler: ExactBackgroundTaskHandler {
  let task: String
  let state: State
  func run(context _: ExactBackgroundWakeContext) -> ExactBackgroundHandlerOutcome {
    state.ran.append(task)
    return .done
  }
}

@main @MainActor struct Probe {
  static let state = State()
  static let system = System(state)
  static let context = CallContext(
    sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app,
    userActivation: true, foreground: true)
  static let slot = "org.example.feeds.refresh"
  static let hour: Int64 = 3_600_000

  static func expect(_ fact: Bool, _ message: String) {
    if !fact { fatalError(message) }
  }
  static func launch() -> (ExactBackgroundCoordinator, ExactBackgroundModule) {
    let file = URL(fileURLWithPath: CommandLine.arguments[1])
    let state = state
    let coordinator = ExactBackgroundCoordinator(
      store: ExactBackgroundFileRegistrationStore(file: file), scheduler: system,
      bundleId: "org.example.feeds",
      declarations: ["feeds", "news"].map { .init(id: $0, kind: .refresh, handler: $0) },
      strictDeclarations: true, clockMs: { state.now },
      reconcileRetry: { _, retry in state.retry = retry })
    let app = NSObject()
    coordinator.serve(app)
    UIApplication.shared.delegate = app
    coordinator.reconcilePendingSlots()
    return (coordinator, ExactBackgroundModule())
  }
  static func register(_ module: ExactBackgroundModule, _ task: String) async throws -> Bool {
    try await module.registerSync(
      context: context, args: .init(taskId: task, minIntervalMs: 6 * hour))
  }
  static func stop(_ module: ExactBackgroundModule, _ task: String) async throws -> Bool {
    try await module.unregisterSync(context: context, args: .init(taskId: task))
  }

  static func main() async throws {
    let unbound = ExactBackgroundModule()
    let capability = try await unbound.queryAvailability(context: context, args: .init())
    expect(capability == .init(supported: true, lifetime: .systemRelaunch),
      "availability must report the host capability without a coordinator")
    do {
      _ = try await register(unbound, "feeds")
      fatalError("an app without a coordinator scheduled a task")
    } catch ModuleCallError.declaredRefusal {}

    let first = launch().1
    let due = state.now + 6 * hour
    _ = try await register(first, "feeds")
    expect(system.due[slot] == due, "first launch")

    state.now += hour
    let (coordinator, second) = launch()
    _ = try await register(second, "feeds")
    expect(system.due[slot] == due, "the second launch moved the date")
    _ = try await second.requestSync(
      context: context, args: .init(taskId: "feeds", minDelayMs: hour))
    expect(system.due[slot] == state.now + hour, "a request sooner than the schedule")

    state.now = due
    let state = state
    var completed = false
    coordinator.handleWake(
      slotIdentifier: slot, onExpiration: { _ in }, complete: { completed = $0 },
      handler: { Handler(task: $0, state: state) })
    expect(completed && state.ran == ["feeds"], "wake ran \(state.ran)")
    expect(system.due[slot] == due + 6 * hour, "the wake asked for no successor")

    system.refreshOff = true
    let availability = try await second.queryAvailability(context: context, args: .init())
    expect(availability == capability, "availability changed when refresh was off")
    do {
      _ = try await register(second, "news")
      fatalError("a refused request looked scheduled")
    } catch ModuleCallError.permissionDenied {}
    system.refreshOff = false

    _ = try await register(second, "news")
    system.refreshOff = true
    system.due.removeAll()
    let gone = try await stop(second, "feeds")
    expect(gone, "the task is gone although iOS refused its neighbour")
    system.refreshOff = false
    state.now += hour
    _ = try await register(second, "news")
    expect(system.due[slot] == due + 6 * hour, "the shared slot was not repaired")
    expect(state.retry != nil, "no retry for the shared slot")
    _ = try await stop(second, "news")
    state.retry?()
    expect(system.due.isEmpty, "a request outlived its task")
    _ = launch()
    expect(system.due.isEmpty, "a later launch scheduled a stopped task")
    print("PROVIDER_PROBE_OK")
  }
}
"#;

fn run_probe(dir: &Path, tag: &str, provider: &str) -> Result<String, String> {
    let work = dir.join(tag);
    std::fs::create_dir_all(&work).map_err(|e| e.to_string())?;
    let binary = work.join("probe");
    let mut swift = Command::new("swiftc");
    swift
        .args(["-swift-version", "6", "-warnings-as-errors", "-I"])
        .arg(dir)
        .arg("-L")
        .arg(dir)
        .args(["-lBackgroundTasks", "-lExactModules", "-Xlinker", "-rpath"])
        .arg("-Xlinker")
        .arg(dir)
        .arg("-o")
        .arg(&binary);
    // One module holds what the app links as four.
    let provider = provider
        .replace("import ExactAppModules\n", "")
        .replace("import ExactBackgroundAdapter\n", "")
        .replace("import UIKit", "import Foundation");
    for (name, text) in [
        ("Store.swift", ADAPTER_STORE),
        ("Adapter.swift", ADAPTER),
        ("App.swift", APP_DOUBLE),
        ("Provider.swift", &provider),
        ("Probe.swift", PROBE),
    ] {
        let path = work.join(name);
        std::fs::write(&path, text).map_err(|e| e.to_string())?;
        swift.arg(path);
    }
    run_cmd(swift).unwrap_or_else(|error| panic!("{tag} must compile:\n{error}"));
    let mut probe = Command::new(binary);
    probe.arg(work.join("registrations.json"));
    run_cmd(probe)
}

#[test]
#[ignore = "compiles the provider and seeded variants with swiftc; run via pkg-background-swift"]
fn a_page_schedules_and_stops_a_refresh_across_launches() {
    let root = std::env::temp_dir().join(format!("exact-bg-provider-{}", std::process::id()));
    std::fs::create_dir_all(&root).unwrap();
    let root = root.as_path();
    build_ios_support(root).expect("compile Swift support modules");
    let seeds = [
        ("availability must report", "supported: true", "supported: false"),
        ("first launch", "minIntervalMs: args.minIntervalMs", "minIntervalMs: 60_000"),
        ("a request sooner than the schedule", "args.minDelayMs ?? 0", "0"),
        (
            "a refused request looked scheduled",
            "throwing: ModuleCallError.permissionDenied(\n              detail: \"iOS schedules no background work for this app.\")",
            "returning: true",
        ),
        (
            "the task is gone although",
            "        // The task is gone. iOS refused the request for the other tasks that share its slot.\n        return true",
            "        return false",
        ),
        ("a request outlived its task", "unregisterSync(taskId: args.taskId)", "unregisterSync(taskId: \"feeds\")"),
    ];
    std::thread::scope(|scope| {
        scope.spawn(|| {
            let output = run_probe(root, "provider", PROVIDER).unwrap();
            assert!(output.contains("PROVIDER_PROBE_OK"), "{output}");
        });
        for (failure, find, replace) in seeds {
            scope.spawn(move || {
                assert!(PROVIDER.contains(find), "no anchor for `{failure}`");
                let run = run_probe(root, failure, &PROVIDER.replacen(find, replace, 1));
                let error = run.expect_err(failure);
                assert!(error.contains(failure), "{error}");
            });
        }
    });
    let _ = std::fs::remove_dir_all(root);
}
