//! Runs the iOS adapter's tap routing on macOS, where `UserNotifications` compiles too. A
//! notification center double stands in for the app's center, which a test process lacks.

use crate::schema;
use exact_module_schema::codegen::generate_swift6;
use std::path::{Path, PathBuf};
use std::process::Command;

const ADAPTER: &str = concat!(
    include_str!("../swift/NotificationPath.swift"),
    include_str!("../swift/ExactNotifications.swift")
);

const PROBE: &str = r#"
import ExactModules
import Foundation
import UserNotifications

final class Center: ExactNotificationCenter, @unchecked Sendable {
  weak var delegate: (any UNUserNotificationCenterDelegate)?
  var permitted = false
  var asked: (@Sendable () -> Void)?
  var prompts = 0
  var destination: String?
  var bodies: [String] = []
  func requestAuthorization(options: UNAuthorizationOptions) async throws -> Bool {
    precondition(options.contains(.alert))
    prompts += 1
    asked?()
    return permitted
  }
  func add(_ request: UNNotificationRequest) async throws {
    destination = request.content.userInfo["exact.tapUrl"] as? String
    bodies.append(request.content.body)
  }
  func removePendingNotificationRequests(withIdentifiers identifiers: [String]) {}
  func removeDeliveredNotifications(withIdentifiers identifiers: [String]) {}
}

final class Taps: @unchecked Sendable {
  let lock = NSLock()
  var taps: [ExactNotificationTap] = []
}

@main
struct Probe {
  @MainActor
  static func main() async {
    let center = Center()
    let taps = Taps()
    let session = ExactNotificationsSession(
      sessionId: 7, generation: 1, allowedSchemes: ["https"], allowedHosts: ["example.com"],
      center: center, onTap: { tap in taps.lock.withLock { taps.taps.append(tap) } })

    // The response arrives in the same main-actor turn that created the session.
    guard let router = center.delegate as? ExactNotificationsCenterRouter else {
      fatalError("no route was installed when the session was returned")
    }
    let url = "https://example.com/item/1"
    let routed = router.deliverTap(
      identifier: session.scopedIdentifier(for: "r1"),
      actionId: UNNotificationDefaultActionIdentifier,
      userInfo: ["exact.tapUrl": url])
    precondition(routed, "the tap was not routed to the session")
    let expected = ExactNotificationTap(
      notificationId: "r1", actionId: UNNotificationDefaultActionIdentifier, tapUrl: url)
    precondition(taps.lock.withLock { taps.taps } == [expected], "taps: \(taps.taps)")

    let call = CallContext(
      sessionId: 7, generation: 1, owner: 0, requestId: 1, origin: .userGesture,
      userActivation: true, foreground: true)
    let note = ExactNotifications_ScheduleLocalArgs(
      id: "r1", title: "Review", body: "Chapter 3", tapUrl: "/imports/42#top", requestPermission: true)
    do {
      try await session.scheduleLocal(context: call, args: note)
      fatalError("a denied reminder was accepted")
    } catch ModuleCallError.permissionDenied {
      precondition(center.bodies.isEmpty)
    } catch { fatalError("unexpected refusal") }
    center.permitted = true
    try! await session.scheduleLocal(context: call, args: note)
    precondition(center.prompts == 2 && center.bodies == ["Chapter 3"])

    precondition(center.destination == "/imports/42#top", "missing reminder path")
    for path in ["//evil.test", "/../x#a", "/%2e%2e/x", "/a%2fb", "https://example.com/x"] {
      let bad = ExactNotifications_ScheduleLocalArgs(
        id: "r2", title: "Review", tapUrl: path, requestPermission: true)
      do {
        try await session.scheduleLocal(context: call, args: bad)
        fatalError("accepted \(path)")
      } catch ModuleCallError.invalidArgument {
        precondition(center.prompts == 2)
      } catch { fatalError("unexpected refusal") }
    }

    // The caller leaves while the prompt is open.
    center.asked = { withUnsafeCurrentTask { $0?.cancel() } }
    let left = Task { try await session.scheduleLocal(context: call, args: note) }
    do {
      try await left.value
      fatalError("a cancelled reminder was accepted")
    } catch is CancellationError {
      precondition(center.bodies == ["Chapter 3"], "a cancelled reminder was posted")
    } catch { fatalError("unexpected refusal") }

    // The last session out restores the prior delegate; its taps stop.
    await session.destroy().value
    precondition(center.delegate == nil, "the router outlived its last session")
    precondition(
      !router.deliverTap(
        identifier: session.scopedIdentifier(for: "r2"), actionId: "a", userInfo: [:]),
      "a destroyed session still received a tap")
    print("ok")
  }
}
"#;

fn run(dir: &Path, args: &[&str]) -> Result<(), String> {
    let out = Command::new("xcrun")
        .current_dir(dir)
        .args(args)
        .output()
        .expect("xcrun is required on macOS to run the Swift adapter probe");
    if out.status.success() {
        Ok(())
    } else {
        Err(format!(
            "{args:?} failed:\n{}",
            String::from_utf8_lossy(&out.stderr)
        ))
    }
}

/// Compiles `adapter` with the generated interface and the runtime, runs the probe, and
/// returns its failure report.
fn run_probe(adapter: &str, tag: &str) -> Result<(), String> {
    run_slice_probe("local", adapter, PROBE, tag)
}

pub(super) fn local_adapter(source: &str) -> String {
    source.replace(
        "import ExactAppModules",
        "@MainActor class ExactModule { func destroy() {} }",
    )
}

fn run_slice_probe(slice: &str, adapter: &str, probe: &str, tag: &str) -> Result<(), String> {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let runtime = root.join("../../apple-runtime/ExactModules.swift");
    let tmp = std::env::temp_dir().join(format!("exact-notif-probe-{tag}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&tmp);
    std::fs::create_dir_all(&tmp).unwrap();
    let stub = generate_swift6(&schema(), slice, "ExactModules").unwrap();
    std::fs::write(tmp.join("Stub.swift"), stub.content).unwrap();
    std::fs::write(tmp.join("Adapter.swift"), local_adapter(adapter)).unwrap();
    std::fs::write(tmp.join("Probe.swift"), probe).unwrap();
    let result = run(
        &tmp,
        &[
            "swiftc",
            "-swift-version",
            "6",
            "-warnings-as-errors",
            "-parse-as-library",
            "-emit-library",
            "-static",
            "-emit-module",
            "-module-name",
            "ExactModules",
            "-o",
            "libExactModules.a",
            runtime.to_str().unwrap(),
        ],
    )
    .and_then(|()| {
        run(
            &tmp,
            &[
                "swiftc",
                "-swift-version",
                "6",
                "-warnings-as-errors",
                "-parse-as-library",
                "-I",
                ".",
                "-L",
                ".",
                "-lExactModules",
                "Stub.swift",
                "Adapter.swift",
                "Probe.swift",
                "-o",
                "probe",
            ],
        )
    })
    .and_then(|()| {
        let out = Command::new(tmp.join("probe"))
            .arg("--exact-background")
            .output()
            .unwrap();
        if out.status.success() && out.stdout == b"ok\n" {
            Ok(())
        } else {
            Err(String::from_utf8_lossy(&out.stderr).into_owned())
        }
    });
    let _ = std::fs::remove_dir_all(&tmp);
    result
}

#[test]
#[ignore = "hourly: compiles ExactNotifications.swift with swiftc"]
fn ios_tap_reaches_a_session_delivered_right_after_initialization() {
    assert_eq!(run_probe(ADAPTER, "real"), Ok(()));

    // Seeded: the join posted to a later main-actor turn misses the cold-launch tap.
    let anchor = "self.router = ExactNotificationsCenterRouter.attach(proxy, to: center)";
    assert_eq!(ADAPTER.matches(anchor).count(), 1);
    let deferred = ADAPTER.replace(
        anchor,
        "self.router = ExactNotificationsCenterRouter.attach(to: center)\n\
         Task { @MainActor in _ = ExactNotificationsCenterRouter.attach(proxy, to: center) }",
    );
    let err = run_probe(&deferred, "deferred").unwrap_err();
    assert!(
        err.contains("the tap was not routed to the session"),
        "{err}"
    );
}

const DOCK_PROBE: &str = r#"
import AppKit
import ExactModules

// Stands in for the generated base class.
@MainActor class ExactModule {
  func destroy() {}
}

@main
struct Probe {
  @MainActor
  static func main() async throws {
    let tile = NSApplication.shared.dockTile
    let module = ExactNotificationsModule()
    let call = CallContext(
      sessionId: 7, generation: 1, owner: 0, requestId: 1, origin: .userGesture,
      userActivation: true, foreground: true)
    try await module.setAppBadge(context: call, args: .init(count: 1234))
    precondition(tile.badgeLabel == Int64(1234).formatted(), "\(tile.badgeLabel ?? "none")")
    do {
      try await module.setAppBadge(context: call, args: .init(count: -1))
      fatalError("a negative number was accepted")
    } catch {}
    precondition(tile.badgeLabel != nil, "a refused number cleared the tile")
    try await module.setAppBadge(context: call, args: .init(count: 0))
    precondition(tile.badgeLabel == nil, "zero stayed on the tile")
    try await module.setAppBadge(context: call, args: .init(count: 2))
    try await module.clearAppBadge(context: call, args: .init())
    precondition(tile.badgeLabel == nil, "the number stayed on the tile")
    print("ok")
  }
}
"#;

#[test]
#[ignore = "hourly: compiles DockBadge.swift with swiftc"]
fn the_dock_tile_shows_and_clears_the_number() {
    let module = include_str!("../swift/PushOnly.swift");
    let badge = include_str!("../swift/DockBadge.swift");
    let adapter = format!("{badge}\n{module}").replace("import ExactAppModules\n", "");
    assert_eq!(
        run_slice_probe("badge", &adapter, DOCK_PROBE, "dock"),
        Ok(())
    );

    // Seeded: zero written as a number stays on the tile.
    let anchor = "args.count == 0 ? nil : args.count.formatted()";
    assert_eq!(adapter.matches(anchor).count(), 1);
    let seeded = adapter.replace(anchor, "args.count.formatted()");
    let err = run_slice_probe("badge", &seeded, DOCK_PROBE, "zero").unwrap_err();
    assert!(err.contains("zero stayed on the tile"), "{err}");
}

#[test]
#[ignore = "hourly: compiles SettingsProvider.swift with swiftc"]
fn settings_read_each_choice_again_without_writing() {
    // The double exposes only a read. A request for authorization or a write cannot compile.
    let adapter = include_str!("../swift/SettingsProvider.swift")
        .replace("import ExactAppModules\n", "")
        .replace("UNUserNotificationCenter.current()", "center");
    let probe = r#"
import ExactModules
import UserNotifications

@MainActor final class ExactNotificationsModule {
  let center = Center()
}

@MainActor final class Center {
  var authorizationStatus = UNAuthorizationStatus.notDetermined
  var alertSetting = UNNotificationSetting.notSupported
  var badgeSetting = UNNotificationSetting.disabled
  func notificationSettings() async -> Center { self }
}

@main struct Probe {
  @MainActor static func main() async throws {
    let module = ExactNotificationsModule()
    let call = CallContext(
      sessionId: 1, generation: 1, owner: 0, requestId: 1, origin: .app,
      userActivation: false, foreground: true)
    func read() async throws -> NotificationSettings {
      try await module.notificationSettings(context: call, args: .init())
    }
    let fresh = try await read()
    precondition(fresh.authorizationStatus == "undetermined" && fresh.alertSetting == "notSupported")
    module.center.authorizationStatus = .authorized
    module.center.alertSetting = .enabled
    module.center.badgeSetting = .enabled
    let both = try await read()
    precondition(both.badgeSetting == "enabled")
    module.center.badgeSetting = .disabled
    let changed = try await read()
    precondition(changed.authorizationStatus == "authorized" && changed.alertSetting == "enabled")
    precondition(changed.badgeSetting == "disabled", "badge choice lost")
    print("ok")
  }
}
"#;
    run_slice_probe("settings", &adapter, probe, "settings").unwrap();
    let seeded = adapter.replace("settings.badgeSetting", "settings.alertSetting");
    let error = run_slice_probe("settings", &seeded, probe, "coupled").unwrap_err();
    assert!(error.contains("badge choice lost"), "{error}");
}

/// `ReminderTap.swift` and the router that hands it a response, without their platform.
fn tap_sources() -> String {
    let router = ADAPTER
        .replace("  import UIKit\n", "")
        .replace("#if os(iOS)", "#if true")
        // The stand-ins are internal.
        .replace("public ", "");
    let tap = include_str!("../swift/ReminderTap.swift")
        .replace("import ExactNotifications\nimport UIKit\n", "");
    format!("{router}\n{tap}")
}

#[test]
#[ignore = "hourly: compiles ReminderTap.swift with swiftc"]
fn a_reminder_opens_its_page_once_for_each_delivery() {
    let probe = include_str!("../tests/ReminderTapProbe.swift");
    let reminder = tap_sources();
    let local = probe.replace("subscribes = true", "subscribes = false");
    run_slice_probe("local", &reminder, &local, "reminder").unwrap();

    let request = include_str!("../swift/PushRequest.swift");
    let presentation = include_str!("../swift/PushPresentation.swift")
        .replace("import ExactNotifications\nimport UIKit\n", "");
    let sources = format!("{reminder}\n{request}\n{presentation}");
    for routes in [true, false] {
        let variant = probe
            .replace(
                "exactQuietPushWhenShown = true",
                "exactQuietPushWhenShown = false",
            )
            .replace(
                "exactPushRoutes = true",
                &format!("exactPushRoutes = {routes}"),
            );
        run_slice_probe("local", &sources, &variant, "default").unwrap();
        if routes {
            let seeded = sources.replace("guard exactQuietPushWhenShown, let", "guard let");
            let error = run_slice_probe("local", &seeded, &variant, "default-seed").unwrap_err();
            assert!(error.contains("wrong default presentation"), "{error}");
        }
    }
    run_slice_probe("local", &sources, probe, "tap").unwrap();

    let seeds = [
        (
            "entry.route == fallback",
            "entry.route != fallback",
            "unknown route hidden",
        ),
        (
            "return target == PushLocation(current)",
            "return target.path == PushLocation(current)?.path",
            "different query hidden",
        ),
        (
            "UIApplication.shared.applicationState == .active,",
            "",
            "inactive app hid a push",
        ),
        (
            "completion(quietPush(path) ? [] : show)",
            "completion(quietPush(path) ? show : show)",
            "encoding",
        ),
        (
            "  UNUserNotificationCenter.current().delegate = app\n",
            "",
            "no delegate heard the tap",
        ),
        (
            "        waitingReminder = tap\n",
            "",
            "a tap before the first window was lost",
        ),
        (
            "  app?.waitingReminder = nil\n",
            "",
            "two windows took one tap",
        ),
        (
            "as? String != delivery else",
            "as? String != \"\" else",
            "one delivery opened twice",
        ),
        (
            "\\(notification.date.timeIntervalSinceReferenceDate):",
            "",
            "the connection lost its tap",
        ),
        (
            "guard actionIdentifier == UNNotificationDefaultActionIdentifier,\n",
            "guard ",
            "another action opened a page",
        ),
        (
            "      !(request.trigger is UNPushNotificationTrigger),\n",
            "",
            "a push opened a page",
        ),
        (
            "      request.identifier.hasPrefix(exactReminderPrefix),\n",
            "",
            "a foreign notification opened a page",
        ),
        (
            "|| response.exactReminderPath != nil,",
            "|| request.content.userInfo[\"exact.tapUrl\"] != nil,",
            "`onTap` missed a response",
        ),
        (
            "      screen.sessions.forEach { $0.syncWindowAuthFence() }\n",
            "",
            "opened before the account check",
        ),
    ];
    std::thread::scope(|scope| {
        for (index, (anchor, seeded, message)) in seeds.into_iter().enumerate() {
            let sources = &sources;
            scope.spawn(move || {
                assert_eq!(sources.matches(anchor).count(), 1, "{anchor}");
                let seeded = sources.replace(anchor, seeded);
                let tag = format!("tap-{index}");
                let error = run_slice_probe("local", &seeded, probe, &tag).unwrap_err();
                assert!(error.contains(message), "{anchor}: {error}");
            });
        }
    });
}

#[test]
#[ignore = "hourly: compiles MacReminderTap.swift with swiftc"]
fn a_tap_opens_its_page_on_a_mac() {
    let doubles = include_str!("../tests/ReminderTapProbe.swift");
    let start = doubles.find("final class UNNotificationRequest").unwrap();
    let end = doubles.find("final class Taps").unwrap();
    let probe = include_str!("../tests/MacReminderTapProbe.swift").to_owned()
        + &doubles[start..end]
            .replace("let targetScene: UIScene?", "let targetScene: Never?")
            .replace("_ scene: UIScene?", "_ scene: Never?");
    let router = ADAPTER.replace("public ", "");
    let tap = include_str!("../swift/MacReminderTap.swift").replace(
        "import AppKit\nimport ExactNotifications\nimport UserNotifications\n",
        "",
    );
    let sources = format!("{router}\n{tap}");
    run_slice_probe("local", &sources, &probe, "mac-tap").unwrap();
    let anchor = "      reminderDelegate = NSApp?.delegate as? UNUserNotificationCenterDelegate\n";
    assert_eq!(sources.matches(anchor).count(), 1);
    let error = run_slice_probe("local", &sources.replace(anchor, ""), &probe, "mac-lost");
    assert!(error.unwrap_err().contains("the tap opened no page"));
    let anchor = "contains(\"--exact-background\")";
    assert_eq!(sources.matches(anchor).count(), 1);
    let asks = sources.replace(anchor, "contains(\"--none\")");
    let error = run_slice_probe("local", &asks, &probe, "mac-asks").unwrap_err();
    assert!(
        error.contains("a hidden run asked for the permission"),
        "{error}"
    );
}
