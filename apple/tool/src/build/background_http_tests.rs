//! A wake of a background task sends the `exact:http` requests of its handler.
use super::*;

#[test]
fn a_handler_is_verified_with_what_a_wake_supplies() {
    let plan = sample_plan();
    let mut manifest = contract::Manifest::default();
    manifest.json = serde_json::json!({
        "background_tasks": [{ "id": "vehicle", "kind": "refresh", "handler": "refreshVehicle" }]
    });
    for (import, grant) in [
        ("exact:secrets", "secret.keep totp.entries"),
        ("exact:http", "net.fetch https://api.example.test"),
    ] {
        let keeps = import == "exact:secrets";
        let name = if keeps { "read" } else { "fetch" };
        let source = |handler: &str| {
            format!(
                "import {{ {name} }} from \"{import}\";\nfunction {handler}() {{ return true; }}\nfunction other() {{ return {name}(\"totp.entries\"); }}\nexport {{ {handler}, other }};"
            )
        };
        let bytes = |handler: &str| {
            let text = source(handler);
            let range = text.rfind("export {").unwrap()..text.len();
            let bindings = [handler, "other"].map(|n| (n.to_owned(), n.to_owned()));
            let input = exact_js_ibex_compile::BundleInput::admit(&text, range.clone(), &bindings);
            let input = input.unwrap();
            let input = if keeps {
                input.with_secrets()
            } else {
                input.with_http()
            };
            let module =
                exact_js_ibex_compile::compile_bundle("app.bundle.mjs", &input, Some(range));
            let (module, lines) = (module.unwrap(), [grant.to_owned()]);
            if keeps {
                module.with_secret_grants(&lines).bytes
            } else {
                module.with_fetch_grants(&lines).bytes
            }
        };
        let verify = |ibc: &[u8]| prepare("com.example.dash", &manifest, &plan, Some(ibc), false);
        let verified = verify(&bytes("refreshVehicle"));
        assert_eq!(verified.unwrap().len(), 1);
        if !keeps {
            let refused = prepare(
                "com.example.dash",
                &pressed_manifest("answer"),
                &pressed_plan(),
                Some(&bytes("answer")),
                false,
            )
            .unwrap_err()
            .to_string();
            assert!(
                refused.contains("Live Activity press") && refused.contains("exact:http"),
                "{refused}"
            );
        }
        let missing = verify(&bytes("renamed")).unwrap_err().to_string();
        assert!(missing.contains("refreshVehicle"), "{missing}");
    }
}

/// The transport reaches each task of an app that imports `exact:http`, and no press.
#[test]
fn only_the_tasks_of_an_app_with_http_get_a_transport() {
    let mut manifest = contract::Manifest::default();
    manifest.json = serde_json::json!({
        "background_tasks": [
            { "id": "vehicle", "kind": "refresh", "handler": "refreshVehicle" },
            { "id": "nights", "kind": "module", "handler": "drainOutbox" }
        ]
    });
    let ibc = valid_sample_ibc();
    let tasks = prepare(
        "com.example.dash",
        &manifest,
        &sample_plan(),
        Some(&ibc),
        false,
    )
    .unwrap();
    let presses = [("fast".to_owned(), "refreshVehicle".to_owned())];
    let sends = "exactInvokeBundledBackgroundHandler(name, context, prepareHTTP: { WakeHTTP($0, context, name) })";
    let plain = "exactInvokeBundledBackgroundHandler(name, context)";
    for app_modules in [false, true] {
        let emit = |tasks: &[_], http| {
            let mut out = String::new();
            emit_hooks(&mut out, tasks, &presses, app_modules, http);
            out
        };
        let with = emit(&tasks, true);
        assert_eq!(with.matches(sends).count(), 2, "{with}");
        assert!(!with.contains(plain), "{with}");
        assert_eq!(with.matches("WakeHTTP").count(), 2, "{with}");
        assert!(
            with.contains("exactInvokeBundledBackgroundHandler(source, context, args)"),
            "{with}"
        );
        let without = emit(&tasks, false);
        assert_eq!(without.matches(plain).count(), 2, "{without}");
        assert!(!without.contains("WakeHTTP"), "{without}");
        assert!(!emit(&[], true).contains("WakeHTTP"));
    }
}

/// Runs the emitted hook and `WakeHTTP.swift` with doubles of the native functions.
#[cfg(target_os = "macos")]
#[test]
fn a_wake_installs_its_transport_and_expiry_cancels_it() {
    let mut manifest = contract::Manifest::default();
    manifest.json = serde_json::json!({
        "background_tasks": [{ "id": "vehicle", "kind": "refresh", "handler": "refreshVehicle" }]
    });
    let ibc = valid_sample_ibc();
    let tasks = prepare(
        "com.example.dash",
        &manifest,
        &sample_plan(),
        Some(&ibc),
        false,
    )
    .unwrap();
    let presses = [("fast".to_owned(), "refreshVehicle".to_owned())];
    let mut hook = String::from("import Foundation\n");
    emit_hooks(&mut hook, &tasks, &presses, false, true);

    let system = SCHEDULER.replace(
        "public final class AppDelegate: NSObject {}\n",
        "public class UIApplication: NSObject { public struct LaunchOptionsKey: Hashable {} }\n\
         @MainActor public final class AppDelegate: NSObject {}\n",
    );
    assert_ne!(system, SCHEDULER);
    let probe = r#"
import Foundation

typealias Start = @convention(c) (
  UnsafePointer<UInt8>?, Int, UnsafePointer<UInt8>?, Int, UnsafeRawPointer?, UnsafeRawPointer?
) -> UnsafeMutableRawPointer?
typealias Control = @convention(c) (UnsafeMutableRawPointer?, Bool) -> Void
func startIbexHTTP(
  _: UnsafePointer<UInt8>?, _: Int, _: UnsafePointer<UInt8>?, _: Int, _: UnsafeRawPointer?,
  _: UnsafeRawPointer?
) -> UnsafeMutableRawPointer? { nil }
func controlIbexHTTP(_: UnsafeMutableRawPointer?, _: Bool) {}

final class Native: @unchecked Sendable {
  var log: [String] = []
  var installs = true
  var duringCall: () -> Void = {}
  let reply = UnsafeMutablePointer<UInt8>.allocate(capacity: 2)
}
let native = Native()

func exact_wake_http_install(
  _: UnsafeMutableRawPointer, _ name: UnsafePointer<UInt8>?, _ count: Int, _: Start, _: Control
) -> UnsafeMutableRawPointer? {
  let handler = String(decoding: UnsafeBufferPointer(start: name, count: count), as: UTF8.self)
  native.log.append("install \(handler)")
  return native.installs ? UnsafeMutableRawPointer(bitPattern: 2) : nil
}
func exact_wake_http_cancel(_: UnsafeMutableRawPointer) { native.log.append("cancel") }
func exact_wake_http_free(_: UnsafeMutableRawPointer) { native.log.append("free") }
func exact_ibex_carrier_call(
  _: UnsafeMutableRawPointer, _: UnsafePointer<UInt8>?, _: Int, _: UnsafePointer<UInt8>?, _: Int,
  _ out: UnsafeMutablePointer<UnsafePointer<UInt8>?>, _ count: UnsafeMutablePointer<Int>
) -> Bool {
  native.log.append("call")
  native.duringCall()
  native.reply[0] = 1
  native.reply[1] = 1
  out.pointee = UnsafePointer(native.reply)
  count.pointee = 2
  return true
}
func loadBundledPlan() throws -> Data { Data([1]) }

@main struct Probe {
  @MainActor static func main() {
    func check(_ log: [String], _ outcome: Bool, _ what: String) {
      guard native.log == log, outcome else {
        fputs("FAIL: \(what): \(native.log)\n", stderr)
        exit(1)
      }
      native.log = []
    }
    let app = AppDelegate()
    _ = app.application(UIApplication(), didFinishLaunchingWithOptions: nil)
    let handler = exactBackgroundHost(for: app)!.handler(for: "vehicle")!

    var wake = ExactBackgroundWakeContext(moduleTask: "vehicle")
    var outcome = handler.run(context: wake)
    check(["install refreshVehicle", "call", "free"], outcome == .done, "a wake sends")

    // The ticket is gone, so a late expiry reaches nothing.
    wake.expire()
    check([], true, "expiry after the wake")

    wake = ExactBackgroundWakeContext(moduleTask: "vehicle")
    native.duringCall = { wake.expire() }
    outcome = handler.run(context: wake)
    check(
      ["install refreshVehicle", "call", "cancel", "free"], outcome == .retry,
      "expiry cancels the request and discards the reply")
    native.duringCall = {}

    native.installs = false
    outcome = handler.run(context: ExactBackgroundWakeContext(moduleTask: "vehicle"))
    check(["install refreshVehicle"], outcome == .retry, "a refused transport runs no handler")
    native.installs = true

    outcome = exactRunActivityPress(
      "refreshVehicle", ExactBackgroundWakeContext(moduleTask: "press"), Data([6, 0, 0, 0, 0]))
    check(["call"], outcome == .done, "a press gets no transport")
  }
}
"#;
    let adapted = |source: &str| {
        [
            "BackgroundTasks",
            "ExactBackgroundAdapter",
            "ExactModules",
            "UIKit",
        ]
        .iter()
        .fold(source.to_owned(), |text, module| {
            text.replace(&format!("import {module}\n"), "")
        })
    };
    let read = |path: &str| adapted(&fs::read_to_string(root().join(path)).unwrap());
    let hook = adapted(&hook);
    let transport = read("apple/background/WakeHTTP.swift");
    let host = read("apple/background/BackgroundHost.swift");
    let store = read("modules/packages/background/swift/ExactBackgroundStore.swift");
    let run = |hook: &str, transport: &str| -> std::result::Result<(), String> {
        let dir = tempfile::tempdir().unwrap();
        let mut compile = std::process::Command::new("swiftc");
        compile.args(["-swift-version", "5", "-o"]);
        compile.arg(dir.path().join("probe"));
        for (name, text) in [
            ("System", &*system),
            ("Store", &*store),
            ("Host", &*host),
            ("Transport", transport),
            ("Hook", hook),
            ("Probe", probe),
        ] {
            let path = dir.path().join(name).with_extension("swift");
            fs::write(&path, text).unwrap();
            compile.arg(path);
        }
        let built = compile.output().unwrap();
        assert!(
            built.status.success(),
            "{}",
            String::from_utf8_lossy(&built.stderr)
        );
        fs::write(dir.path().join("app.ibc"), [1]).unwrap();
        let out = std::process::Command::new(dir.path().join("probe"))
            .output()
            .unwrap();
        let error = String::from_utf8_lossy(&out.stderr).into_owned();
        out.status.success().then_some(()).ok_or(error)
    };
    let without = |text: &str, part: &str| {
        assert_eq!(text.matches(part).count(), 1, "{text}");
        text.replace(part, "")
    };
    let unwired = without(&hook, ", prepareHTTP: { WakeHTTP($0, context, name) }");
    let deaf = without(
        &transport,
        "    context.onExpire { [weak self] in self?.cancel() }\n",
    );
    std::thread::scope(|scope| {
        let whole = scope.spawn(|| run(&hook, &transport));
        let unwired = scope.spawn(|| run(&unwired, &transport));
        let deaf = scope.spawn(|| run(&hook, &deaf));
        whole.join().unwrap().unwrap();
        let error = unwired.join().unwrap().unwrap_err();
        assert!(error.contains("FAIL: a wake sends"), "{error}");
        let error = deaf.join().unwrap().unwrap_err();
        assert!(error.contains("FAIL: expiry cancels"), "{error}");
    });
}
