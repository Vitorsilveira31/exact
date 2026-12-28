use super::super::core_product::{registered_product, Own};
use super::*;

const APP: &str = r#"type PushStart = { kind: string, generation: string, shape: string }
type Facts = { FIELDS }
type Fast = { left: number, note: string? }
component App:
  resource facts = exactActivities() as shape Facts
  view:
    text `${facts.READ}`
component FastActivity:
  props:
    left: number
    note: string?
  view:
    view slot="lockScreen":
      text `${left}`
    view slot="compactLeading":
      text `${left}`
    view slot="compactTrailing":
      text `${left}`
    view slot="minimal":
      text `${left}`
    view slot="expanded":
      view slot="leading":
        text `${left}`
      view slot="trailing":
        text `${left}`
      view slot="center":
        text `${left}`
      view slot="bottom":
        text `${left}`
"#;

/// The header, the registry and the keys of the app that reads the fields.
fn linked(fields: &str, read: &str, push: bool, declared: bool) -> (String, String, String) {
    let app = tempfile::tempdir().unwrap();
    let source = APP.replace("FIELDS", fields).replace("READ", read);
    std::fs::write(app.path().join("app.contract"), &source).unwrap();
    let entry = |kind: &str, push: bool| {
        json!({
            "kind": kind, "component": "FastActivity", "state": "Fast",
            "preview": {"left": 3, "note": null}, "push": push, "frequent": push,
        })
    };
    let entries = if declared {
        vec![entry("fast", push), entry("quiet", false)]
    } else {
        Vec::new()
    };
    let json = json!({
        "app": {"id": "dev.exact.fast", "name": "Fast"},
        "live_activities": entries,
    });
    std::fs::write(app.path().join("app.json"), json.to_string()).unwrap();
    let manifest = contract::Manifest::read(app.path()).unwrap();
    let plan = contract::compile_path(&app.path().join("app.contract")).unwrap();
    let mut own = registered_product(&plan, Own::Core, false, false);
    let (mut header, mut registry) = (String::new(), String::new());
    let out = (&mut header, &mut registry);
    own.emit_activities(false, app.path(), &manifest, out)
        .unwrap();
    let mut keys = exact_apple_stamp::plist::PlistOptions::default();
    own.apply_plist(&mut keys);
    let sdk = exact_apple_stamp::SdkTarget::Device;
    let grants = own
        .packages
        .ios_entitlements(&manifest, "dev.exact.fast", sdk, false, false);
    let keys = format!(
        "{} {:?} {}",
        keys.live_activities,
        keys.flags,
        grants.plist(false).contains("aps-environment")
    );
    (header, registry, keys)
}

const TOKEN: (&str, &str) = ("pushToStartToken: string?", "pushToStartToken ?? \"\"");

/// The kinds in one of the generated lists.
fn kinds(registry: &str, name: &str) -> Vec<String> {
    let start = format!("let {name} = ");
    let line = registry.lines().find_map(|l| l.strip_prefix(&start));
    let text: String = serde_json::from_str(line.unwrap()).unwrap();
    let entries: Vec<Value> = serde_json::from_str(&text).unwrap();
    for (entry, digest) in entries
        .iter()
        .flat_map(|e| [(e, "generation"), (e, "shape")])
    {
        assert_eq!(entry[digest].as_str().unwrap().len(), 64, "{text}");
    }
    let kinds = entries.iter().map(|e| e["kind"].as_str().unwrap().into());
    kinds.collect()
}

/// P9: only an app that declares an activity and uses it links ActivityKit, and only an entry
/// with `push` signs for pushes.
#[test]
fn an_app_links_its_activities_and_the_token_of_those_with_push() {
    for push in [true, false] {
        let (header, registry, keys) = linked(TOKEN.0, TOKEN.1, push, true);
        assert!(header.contains("exact_session_activity_sends"), "{header}");
        assert_eq!(registry.matches("import ActivityKit").count(), 1);
        assert_eq!(kinds(&registry, "activityEntries"), ["fast", "quiet"]);
        assert!(registry.contains(r#""fast": "Fast","#));
        let pushed: &[&str] = if push { &["fast"] } else { &[] };
        assert_eq!(kinds(&registry, "pushStartEntries"), pushed);
        let expected = if push {
            "true {\"NSSupportsLiveActivitiesFrequentUpdates\"} true"
        } else {
            "true {} false"
        };
        assert_eq!(keys, expected);
    }
    let (header, registry, keys) = linked(TOKEN.0, TOKEN.1, true, false);
    assert_eq!((&*header, &*registry), ("", ""));
    assert_eq!(keys, "false {} false");
}

#[cfg(target_os = "macos")]
fn swift(sdk: &str, target: &str, mode: &[&str], file: &Path, source: &str) {
    std::fs::write(file, source).unwrap();
    let out = std::process::Command::new("xcrun")
        .args([
            "--sdk",
            sdk,
            "swiftc",
            "-parse-as-library",
            "-target",
            target,
        ])
        .args(["-swift-version", "5"])
        .args(mode)
        .arg(file)
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{}",
        String::from_utf8_lossy(&out.stderr)
    );
}

#[cfg(target_os = "macos")]
#[test]
fn the_app_s_half_compiles_for_the_oldest_ios() {
    let (_, registry, _) = linked(TOKEN.0, TOKEN.1, true, true);
    let app = r#"
import UIKit
func pressActivity(_ kind: String, _ args: [String]) async {}
final class SessionView: UIView {
  var session: UnsafeMutableRawPointer?
  func take() {}
  func refuse(_ error: String) {}
  func sessionError() -> String { "" }
}
func exact_session_activities(
  _: UnsafeMutableRawPointer?, _: UnsafePointer<UInt8>?, _: Int
) -> Int32 { 0 }
func exact_session_activity_sends(
  _: UnsafeMutableRawPointer?, _: UnsafeMutablePointer<UnsafePointer<UInt8>?>?,
  _: UnsafeMutablePointer<Int>?
) -> Bool { false }
func exact_session_activity_answer(
  _: UnsafeMutableRawPointer?, _: UInt64, _: Bool, _: UnsafePointer<UInt8>?, _: Int
) -> Bool { false }
"#;
    let dir = tempfile::tempdir().unwrap();
    swift(
        "iphonesimulator",
        "arm64-apple-ios16.0-simulator",
        &["-typecheck"],
        &dir.path().join("App.swift"),
        &(registry + app + include_str!("../../../activities/Press.swift")),
    );
}

/// The payload of `modules/BUILTINS.md`, read as ActivityKit reads it.
#[cfg(target_os = "macos")]
#[test]
fn activitykit_reads_the_push_that_starts_an_activity() {
    let check = r#"
struct Start: Decodable {
  struct Aps: Decodable {
    var attributes: ExactActivityAttributes
    var state: ExactActivityAttributes.ContentState
    enum CodingKeys: String, CodingKey { case attributes, state = "content-state" }
  }
  var aps: Aps
}
@main struct Check {
  static func main() throws {
    let text = """
      {"aps":{"timestamp":1767052800,"event":"start","attributes-type":"ExactActivityAttributes",
      "attributes":{"kind":"fast","generation":"g","shape":"s"},
      "content-state":{"shape":"s","state":{"left":16.5,"note":null,"days":["Mo"],"on":true}},
      "alert":{"title":"Fast started","body":""}}}
      """
    let start = try JSONDecoder().decode(Start.self, from: Data(text.utf8)).aps
    let state = ActivityJSON.object([
      "left": .number(16.5), "note": .null, "days": .array([.string("Mo")]), "on": .bool(true),
    ])
    guard start.attributes == ExactActivityAttributes(kind: "fast", generation: "g", shape: "s"),
      start.state == ExactActivityAttributes.ContentState(shape: "s", state: state)
    else { fatalError("the start is lost") }
    let again = try JSONDecoder().decode(ActivityJSON.self, from: JSONEncoder().encode(state))
    guard again == state else { fatalError("the state changes when it is written") }
  }
}
"#;
    let dir = tempfile::tempdir().unwrap();
    let program = dir.path().join("check");
    let attributes = include_str!("../../../activities/Attributes.swift");
    swift(
        "macosx",
        "arm64-apple-macos13.0",
        &["-o", program.to_str().unwrap()],
        &dir.path().join("Check.swift"),
        &format!("{attributes}{check}"),
    );
    assert!(std::process::Command::new(program)
        .status()
        .unwrap()
        .success());
}

#[test]
fn a_literal_activity_kind_checks_the_state_argument() {
    let app = tempfile::tempdir().unwrap();
    let path = app.path().join("app.contract");
    let source = APP
        .replace("FIELDS", "linked: bool")
        .replace("READ", "linked")
        .replace(
            "component App:",
            r#"type Wrong = { time: number }
type Started = { id: string }
component App:
  mutation started as shape Started
  action start:
    let stateArg = Wrong(time=4)
    send started = startActivity("fast", stateArg)"#,
        )
        .replace(
            "    text `${facts.linked}`",
            r#"    button "Start" press=start"#,
        );
    std::fs::write(&path, &source).unwrap();
    let manifest = json!({
        "app": {"id":"dev.exact.fast","name":"Fast"},
        "live_activities": [{"kind":"fast", "state":"Fast", "component":"FastActivity",
            "preview":{"left":3,"note":null}}]
    });
    std::fs::write(app.path().join("app.json"), manifest.to_string()).unwrap();
    let error = contract::compile_path(&path)
        .err()
        .expect("wrong activity state");
    assert_eq!(error.id, "type-activity-send", "{error:?}");
    assert!(error.message.contains("Wrong") && error.message.contains("Fast"));
    let line = source.lines().nth(error.span.line as usize - 1).unwrap();
    assert!(line[error.span.col as usize - 1..].starts_with("stateArg"));
    let computed = source
        .replace(
            "    send started",
            "    let kind = \"fast\"\n    send started",
        )
        .replace("startActivity(\"fast\"", "startActivity(kind");
    std::fs::write(&path, computed).unwrap();
    contract::compile_path(&path).unwrap();
}

#[test]
fn only_a_reachable_activity_selects_the_press_host() {
    use crate::build::{core_product::Selected, BuildAction};
    let manifest = contract::Manifest {
        json: json!({"live_activities": [{"kind":"fast", "press":"answer"}]}),
        ..Default::default()
    };
    let reader = contract::compile(
        r#"type Facts = { linked: bool }
component App:
  resource facts = exactActivities() as shape Facts
  view:
    text `${facts.linked}`
"#,
    )
    .unwrap();
    let plain = contract::compile("component App:\n  view:\n    text \"Hello\"\n").unwrap();
    for (plan, origin, active) in [
        (&plain, false, false),
        (&reader, true, false),
        (&reader, false, true),
    ] {
        let mut own = Selected::of(&BuildAction::Link);
        let manifest = for_plan(&manifest, plan, origin);
        own.activity_presses = pressed(&manifest);
        own.configure_plan_providers(plan, &manifest.json, (false, false, origin))
            .unwrap();
        assert_eq!(own.activity_presses, active);
        assert_eq!(own.background_tasks, active);
        assert_eq!(own.is_core(), active);
    }
}
