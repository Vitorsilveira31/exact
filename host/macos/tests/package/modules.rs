//! Apps that load their modules from the bundle.
use super::*;

#[test]
#[ignore = "links and launches a routed AppKit release without native chrome"]
fn routed_home_links_with_the_minimal_session() {
    let ws = workspace_root();
    let out = ws.join("target/macos-routed-home");
    let product = build_app(
        &ws.join("host/macos/tests/package/routed"),
        &release_in(out.clone()),
    )
    .unwrap();
    assert!(product.no_std);
    let probe = run_with_probe(&product.executable, &out.join("home.json"));
    assert_eq!(probe["window_count"], 1);
    assert_eq!(probe_texts(&probe), ["Home"]);
}

#[test]
#[ignore = "builds Shop and navigates to its AppKit entry control"]
fn shop_loads_local_modules_in_the_search_tab() {
    shop_search(false);
}

#[test]
#[ignore = "builds release Shop with the AppKit list worker and navigates to its entry control"]
fn shop_loads_local_modules_on_the_list_worker() {
    shop_search(true);
}

fn shop_search(release: bool) {
    let dir = tempfile::tempdir().unwrap();
    let product = build_app(
        &workspace_root().join("apps/shop"),
        &MacosBuildOptions {
            release,
            out_dir: Some(dir.path().join("out")),
            unsigned: true,
            ..Default::default()
        },
    )
    .unwrap();
    let receipt =
        fs::read_to_string(product.bundle.join("Contents/Resources/ExactModules.json")).unwrap();
    assert!(receipt.contains("local/item-entry") && receipt.contains("local/item-code"));
    let probe = run_with_probe_and_script(
        &product.executable,
        &dir.path().join("report.json"),
        Some("press:tab-search"),
    );
    assert!(
        probe_texts(&probe).contains(&"Search products by name."),
        "{probe}"
    );
}

#[test]
#[ignore = "selects rows in an AppKit window and reads their App Entities after they recycle"]
fn selected_entities_outlive_their_rows() {
    let ws = workspace_root();
    exercise_window(
        &ws.join("apple/tool/tests/list/entities"),
        &ws.join("target/macos-library-entities"),
        "Library",
        include_str!("EntitiesWindow.swift"),
        false,
    );
}

#[test]
#[ignore = "builds and launches a collection app with a native view"]
fn a_collection_app_reads_its_version_and_the_events_of_a_native_view() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path().join("app");
    let module = app.join("modules/dial");
    fs::create_dir_all(module.join("apple")).unwrap();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"test.exact.dial","name":"Dial","version":"2.4","buildNumber":"17"},"packages":["local/dial"]}"#,
    )
    .unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  view dial-box:\n    event turned(degrees: number)\n",
    )
    .unwrap();
    fs::write(
        module.join("apple/Dial.swift"),
        r#"import AppKit
import ExactAppModules

final class DialModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Dial.tag: Dial.factory { _, events in Dial(events: events) }]
  }
}

final class Dial: LocalDial_DialBox {
  private let box = NSView()
  override var view: ExactNativeView { box }
  override init(events: ExactNativeEvents) {
    super.init(events: events)
    DispatchQueue.main.async { [weak self] in try? self?.emitTurned(90) }
  }
}
"#,
    )
    .unwrap();
    fs::write(
        app.join("app.contract"),
        r#"use dial-box from "local/dial"
type Note = { id: string }
type Build = { version: string, buildNumber: string }
collection notes: Note key id origin:
  order (id)
component App:
  resource release = exactDelivery() as shape Build
  state degrees = 0
  action turn(value: number):
    degrees = value
  view:
    column:
      text `Version ${release.version} (${release.buildNumber})`
      dial-box turned=turn width=40 height=40
      if degrees > 0:
        text `Turned ${degrees}` testId="turned"
      list virtualized=true height=240 estimated-item-height=48:
        for note in notes:
          row height=48:
            text note.id
"#,
    )
    .unwrap();
    let host = build_app(
        &app,
        &MacosBuildOptions {
            out_dir: Some(dir.path().join("out")),
            ..Default::default()
        },
    )
    .unwrap();
    let report = dir.path().join("probe.json");
    let mut cmd = Command::new(&host.executable);
    cmd.args(["--exact-background", "--exact-exit-after-probe"])
        .args(["--exact-script", "wait-for:turned:10000", "--exact-probe"])
        .arg(&report)
        .arg("--exact-origin-dir")
        .arg(dir.path().join("data"));
    assert!(run_probe_command(&host.executable, &mut cmd).success());
    let probe = serde_json::from_slice(&fs::read(report).unwrap()).unwrap();
    let texts = probe_texts(&probe);
    assert!(texts.contains(&"Turned 90"), "{probe}");
    assert!(texts.contains(&"Version 2.4 (17)"), "{texts:?}");
}

#[test]
#[ignore = "counts the observations of a Swift provider in an AppKit window"]
fn readers_of_one_stream_share_an_observation() {
    let ws = workspace_root();
    let app = ws.join("apple/tool/tests/native_views/streams");
    let steps = fs::read_to_string(app.join("steps.swift")).unwrap();
    exercise_window(
        &app,
        &ws.join("target/macos-streams"),
        "Streams",
        &include_str!("StreamsWindow.swift").replace("STEPS", &steps),
        true,
    );
}

pub(super) fn check_app_modules(cache: &Path) {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::write(app.join("app.contract"), include_str!("Panel.contract")).unwrap();
    fs::create_dir_all(app.join("modules/apple")).unwrap();
    fs::write(
        app.join("modules/apple/Panel.swift"),
        include_str!("../NativePanel.swift"),
    )
    .unwrap();
    fs::write(
        app.join("app.json"),
        r#"{
        "app":{"id":"org.example.launchparts","name":"LaunchParts"},
        "modules":["sample-panel","later-panel"],
        "launch":["reader","gate"],
        "host":{"macos":{"resources":[{"from":"sample","to":"Resources/Example/data.txt"}]}}
    }"#,
    )
    .unwrap();
    fs::write(app.join("sample"), "sample data").unwrap();
    for (name, source) in [
        (
            "reader",
            r#"import Foundation
enum ReaderLaunch: ExactLaunchPart {
  static func launch() throws -> () -> Void {
    let file = Bundle.main.resourceURL!.appendingPathComponent("Example/data.txt")
    print(try String(contentsOf: file, encoding: .utf8))
    return { print("reader closed") }
  }
}"#,
        ),
        (
            "gate",
            r#"import Foundation
enum GateLaunch: ExactLaunchPart {
  static func launch() throws -> () -> Void {
    print("gate open")
    if CommandLine.arguments.contains("--refuse") { throw CocoaError(.userCancelled) }
    return { print("gate closed") }
  }
}"#,
        ),
    ] {
        let root = app.join(format!("modules/{name}/apple/launch"));
        fs::create_dir_all(&root).unwrap();
        fs::write(root.join(format!("{name}.swift")), source).unwrap();
    }
    let host = exact_macos::build::build_or_stamp_dev_host_generation(app, cache, Some(3)).unwrap();
    assert!(host.bundle.starts_with(cache.join("app-gen-3")));
    let log = app.join("events");
    for mode in ["--refuse", "--refuse-props", "normal", "--close-at-quit"] {
        let report = app.join(format!("{mode}.json"));
        let mut cmd = Command::new(&host.executable);
        cmd.current_dir(app)
            .env("CFFIXED_USER_HOME", app)
            .args([
                "--exact-background",
                "--exact-exit-after-probe",
                "--exact-probe",
            ])
            .arg(&report)
            .stdout(fs::File::create(&log).unwrap());
        if mode != "normal" {
            cmd.arg(mode);
        }
        if mode != "--refuse" {
            cmd.args([
                "--exact-script",
                "scroll:rows:900;scroll-settle:rows;press:other",
            ]);
        }
        let status = run_probe_command(&host.executable, &mut cmd);
        let events = fs::read_to_string(&log).unwrap();
        if mode == "--refuse" {
            assert!(!status.success() && !report.exists());
            assert_eq!(events, "sample data\ngate open\nreader closed\n");
        } else {
            assert!(status.success());
            let scene = serde_json::from_slice(&fs::read(report).unwrap()).unwrap();
            let labels = probe_texts(&scene);
            assert!(
                labels.contains(&"mounted") && !labels.contains(&"stale"),
                "{scene}"
            );
            assert_eq!(scene["script"]["steps"], 3, "{scene}");
            assert_eq!(scene["script"]["missed"], serde_json::json!([]), "{scene}");
            assert_eq!(scene["window_count"], 2, "{scene}");
            let recovery = if mode == "--refuse-props" {
                "panel recovered\n"
            } else {
                ""
            };
            assert_eq!(
                events,
                format!("sample data\ngate open\n{recovery}panel module closed\nauxiliary module closed\ngate closed\nreader closed\n")
            );
        }
    }
}
