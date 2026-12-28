//! Installed packages: their pins, grants, hosts and starters.

use super::*;

#[test]
fn installed_build_checks_the_pin_before_planning_or_exporting() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::write(
        app.join("app.contract"),
        "component App:\n  view:\n    text \"Hello\"\n",
    )
    .unwrap();
    let core = app.join("a".repeat(64));
    fs::create_dir(&core).unwrap();
    let entry =
        exact_toolchain::component_entry(exact_toolchain::Component::Core, exact_toolchain::TARGET);
    let manifest = serde_json::json!({
        "version": 2, "commit": "b".repeat(40), "target": exact_toolchain::TARGET,
        "component": "core", "parts": {},
        "files": { (entry): {"sha256":"d".repeat(64), "bytes":1, "executable":true} }
    });
    fs::write(core.join("manifest.json"), manifest.to_string()).unwrap();
    for (platform, extra) in [
        ("android", vec![]),
        ("macos", vec![]),
        ("macos", vec!["--export-host-pack"]),
    ] {
        let output = std::process::Command::new(env!("CARGO_BIN_EXE_exact"))
            .current_dir(app)
            .env("EXACT_TOOLCHAIN_ROOT", &core)
            .args(["build", platform, "--release", "--plan", "--json"])
            .args(extra)
            .output()
            .unwrap();
        let result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        assert_eq!(result["result"]["state"], "blocked", "{result}");
        assert!(!result["result"]["blockers"].as_array().unwrap().is_empty());
        assert!(!app.join(".exact/build").exists());
    }
}

#[test]
fn installing_a_device_provider_keeps_grants_with_the_app_author() {
    use exact_module_schema::{local, Target};
    for (name, operation, grants) in [
        ("contacts", "findContacts", &["contacts.read"][..]),
        ("reminders", "addReminder", &["reminders.write"]),
        ("camera", "requestCamera", &["media.camera"]),
        (
            "speech",
            "startListening",
            &["media.microphone", "speech.recognize"],
        ),
    ] {
        let tmp = tempfile::tempdir().unwrap();
        let app = tmp.path();
        let manifest = app.join("app.json");
        fs::write(
            &manifest,
            r#"{"app":{"id":"dev.exact.read","name":"Read"}}"#,
        )
        .unwrap();
        let install = || exact_cli::run(&["module".into(), "install".into(), name.into()], app);
        let out = install();
        assert_eq!(out.verdict, Verdict::Pass, "{name}: {:?}", out.findings);
        let package = format!("local/{name}");
        let mut doc: serde_json::Value =
            serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
        assert!(doc.get("grants").is_none());
        assert_eq!(doc["packages"][0], package);
        assert_ne!(install().verdict, Verdict::Pass);
        doc["grants"] = serde_json::json!(grants);
        fs::write(&manifest, doc.to_string()).unwrap();
        for target in [Target::Ios, Target::Macos] {
            let schema = local::load(app, &package, target).unwrap();
            assert!(schema
                .operations
                .iter()
                .any(|o| o.name == operation && o.requires_user_activation));
            let refused = local::apple_access(app, &package, target, &schema.slices[0].grants);
            assert!(refused.err().unwrap().missing_purpose.is_some());
        }
        if name == "camera" {
            local::load(app, &package, Target::Web).unwrap();
        }
    }
}

#[test]
fn named_sources_can_use_installed_files_only_after_the_app_grants_access() {
    use exact_module_schema::{local, Target};
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.files","name":"Cache"}}"#,
    )
    .unwrap();
    let out = exact_cli::run(&["module".into(), "install".into(), "storage".into()], app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    fs::write(app.join("app.contract"), "component App:\n  resource queued = countFiles() as shape number\n  view:\n    text `Pending ${queued}`\n").unwrap();
    fs::write(
        app.join("app.ts"),
        r#"import { listFiles } from "local/storage";
export async function countFiles(): Promise<number> {
  const names = await listFiles({cache: false});
  return names.length;
}
"#,
    )
    .unwrap();
    for host in ["ios", "macos", "android"] {
        let target = match host {
            "ios" => Target::Ios,
            "macos" => Target::Macos,
            _ => Target::Android,
        };
        local::load(app, "local/storage", target).unwrap();
        let check = || exact_cli::run(&["check".into(), host.into()], app);
        let grant = |approved| {
            let grants = if approved {
                vec!["storage.files"]
            } else {
                Vec::new()
            };
            let doc = serde_json::json!({"app":{"id":"dev.exact.files","name":"Cache"},
                "packages":["local/storage"],"grants":grants});
            fs::write(app.join("app.json"), doc.to_string()).unwrap();
        };
        grant(true);
        let out = check();
        assert_eq!(out.verdict, Verdict::Pass, "{host}: {:?}", out.findings);
        grant(false);
        assert_ne!(check().verdict, Verdict::Pass, "{host}");
    }
}

#[test]
fn seeded_window_capture_requires_its_own_grant_on_macos_and_windows() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let manifest = app.join("app.json");
    let mut doc = serde_json::json!({"app":{"id":"example.capture","name":"Capture"}});
    fs::write(&manifest, doc.to_string()).unwrap();
    let install = ["module", "install", "window-capture"].map(String::from);
    let out = exact_cli::run(&install, app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let page =
        include_str!("../../../modules/schema/src/local/install/window-capture/example.contract");
    assert!(include_str!("../../../modules/AUTHORING.md").contains(page));
    fs::write(app.join("app.contract"), page).unwrap();
    doc["packages"] = serde_json::json!(["local/window-capture"]);
    let check = |host: &str| exact_cli::run(&["check".into(), host.into()], app);
    doc["grants"] = serde_json::json!(["device.screen-capture"]);
    fs::write(&manifest, doc.to_string()).unwrap();
    for host in ["macos", "windows"] {
        let out = check(host);
        assert_ne!(out.verdict, Verdict::Pass, "{host}");
        assert!(
            format!("{:?}", out.findings).contains("device.window-capture"),
            "{host}: {:?}",
            out.findings
        );
    }
    doc["grants"] = serde_json::json!(["device.window-capture"]);
    fs::write(&manifest, doc.to_string()).unwrap();
    for host in ["macos", "windows"] {
        let out = check(host);
        assert_eq!(out.verdict, Verdict::Pass, "{host}: {:?}", out.findings);
    }
    for host in ["linux", "ios", "web", "android"] {
        let out = check(host);
        let why = format!("{:?}", out.findings);
        assert!(why.contains("window-capture"), "{host}: {why}");
        if host != "web" {
            assert!(why.contains("macOS or Windows"), "{host}: {why}");
        }
        assert_ne!(out.verdict, Verdict::Pass, "{host}");
    }
}

#[test]
fn seeded_a_desktop_app_moves_its_window_without_a_press() {
    use exact_module_schema::{local, Target};
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.reader","name":"Reader"}}"#,
    )
    .unwrap();
    let run = |line: &str| {
        let arguments: Vec<String> = line.split(' ').map(String::from).collect();
        let out = exact_cli::run(&arguments, app);
        (out.verdict == Verdict::Pass, format!("{:?}", out.findings))
    };
    let (passed, said) = run("module install desktop-window");
    assert!(passed, "{said}");
    let page =
        include_str!("../../../modules/schema/src/local/install/desktop-window/reader.contract");
    let guide = include_str!("../../../modules/AUTHORING.md");
    assert!(guide.contains(page), "the guide has another page");
    fs::write(app.join("app.contract"), page).unwrap();
    let (passed, said) = run("check macos");
    assert!(passed, "{said}");
    // The page moves the window when a reply arrives and at launch.
    let schema = local::load(app, "local/desktop-window", Target::Macos).unwrap();
    assert!(schema
        .operations
        .iter()
        .all(|op| !op.requires_user_activation));
    let (passed, said) = run("check windows");
    assert!(passed, "{said}");
    let (passed, said) = run("check linux");
    let reason = "Wayland does not let an app place its window.";
    assert!(!passed && said.contains(reason), "{said}");
}

#[test]
fn scan_labels_from_bytes_without_camera_access() {
    use exact_module_schema::{local, Target};
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"dev.exact.labels","name":"Labels"}}"#,
    )
    .unwrap();
    let out = exact_cli::run(&["module".into(), "install".into(), "scanner".into()], app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    for target in [Target::Ios, Target::Macos] {
        let schema = local::load(app, "local/scanner", target).unwrap();
        assert!(schema.slices[0].grants.is_empty());
        for name in ["recognizeText", "recognizeLines", "readBarcodes"] {
            assert!(schema
                .operations
                .iter()
                .any(|o| o.name == name && !o.requires_user_activation));
        }
    }
    assert!(local::load(app, "local/scanner", Target::Android).is_err());
}

#[test]
fn install_metro_map_with_a_live_route_only_on_web() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.metro","name":"Metro"}}"#,
    )
    .unwrap();
    let out = exact_cli::run(&["module".into(), "install".into(), "maps".into()], app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let sdk = app.join("modules/maps/node_modules/maplibre-gl");
    fs::create_dir_all(sdk.join("dist")).unwrap();
    fs::write(sdk.join("index.js"), "export default {}").unwrap();
    fs::write(sdk.join("dist/maplibre-gl.css"), "").unwrap();
    let source = include_str!("../../../modules/schema/src/local/install/maps/metro.contract");
    let entry = app.join("app.contract");
    fs::write(&entry, source).unwrap();
    let check = |host: &str| exact_cli::run(&["check".into(), host.into()], app);
    let out = check("web");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    for host in ["ios", "macos", "android", "linux", "windows"] {
        let out = check(host);
        let remedy = format!("modules/maps/{host}/");
        assert!(
            out.findings
                .iter()
                .any(|d| d.message.contains("contract-module-target-unsupported")
                    && d.message.contains(&remedy)),
            "{host}: {:?}",
            out.findings
        );
    }
    fs::write(&entry, source.replace("styleUrl=\"/style.json\"", "")).unwrap();
    let out = check("web");
    assert!(
        out.findings.iter().any(|d| d.message.contains("styleUrl")),
        "{:?}",
        out.findings
    );
}

#[test]
fn install_readings_and_name_the_plain_text_on_unsupported_hosts() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.reading","name":"Reading"}}"#,
    )
    .unwrap();
    let install = ["module", "install", "reading-text"].map(String::from);
    let out = exact_cli::run(&install, app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    fs::write(
        app.join("app.contract"),
        include_str!("../../../modules/schema/src/local/install/reading-text/sentence.contract"),
    )
    .unwrap();
    for host in ["web", "ios", "macos", "android", "linux", "windows"] {
        let out = exact_cli::run(&["check".into(), host.into()], app);
        if matches!(host, "web" | "ios" | "macos") {
            assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
            continue;
        }
        assert!(
            out.findings.iter().any(|d| {
                d.message.contains("contract-module-target-unsupported")
                    && d.message.contains("local/reading-text")
                    && d.message.contains("show the sentence in a `text`")
            }),
            "{host}: {:?}",
            out.findings
        );
    }

    // Only hosts without an installable provider need a plain sentence.
    let advised = |host: &str| {
        let out = exact_cli::run(&["check".into(), host.into()], app);
        let missing = format!("needs a {host} implementation");
        let mut said = out.findings.iter().map(|d| &d.message);
        let said = said.find(|m| m.contains(&missing));
        said.unwrap_or_else(|| panic!("{host}: {:?}", out.findings))
            .contains("module install")
    };
    assert!(advised("android"));
    let modules = app.join("modules");
    for folder in ["apple", "ios", "macos", "web"] {
        fs::rename(modules.join("reading-text").join(folder), app.join(folder)).unwrap();
    }
    for host in ["web", "ios", "macos"] {
        assert!(!advised(host), "{host}");
    }
    fs::rename(modules.join("reading-text"), modules.join("story")).unwrap();
    for file in ["app.json", "app.contract"] {
        let source = fs::read_to_string(app.join(file)).unwrap();
        fs::write(
            app.join(file),
            source.replace("local/reading-text", "local/story"),
        )
        .unwrap();
    }
    assert!(!advised("android"));
}

#[test]
fn apple_only_packages_run_their_readers_and_refuse_other_hosts() {
    let packages = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../modules/packages");
    for (name, calls, instead) in [
        ("translation", 3, "show the original text"),
        ("dictionary", 2, "link to a dictionary page"),
    ] {
        let package = format!("@exact/{name}");
        let app = tempfile::tempdir().unwrap();
        for file in ["app.contract", "app.json", "app.test.contract"] {
            let reader = packages.join(name).join("tests/reader");
            fs::copy(reader.join(file), app.path().join(file)).unwrap();
        }
        for host in ["ios", "macos", "web", "android", "linux", "windows"] {
            let result = exact_cli::run(&["check".into(), host.into()], app.path());
            if matches!(host, "ios" | "macos") {
                assert_eq!(result.exit_code, 0, "{host}: {:?}", result.findings);
                let inspect = exact_cli::run(
                    &["module".into(), "inspect".into(), host.into()],
                    app.path(),
                );
                let receipt: exact_module_schema::local::Release =
                    serde_json::from_value(inspect.result["surface"].clone()).unwrap();
                let entries = &receipt.surface.entries;
                assert_eq!(entries.len(), calls);
                assert!(entries.iter().all(|e| e.package_id == package));
                assert!(!receipt.delivery_capabilities().is_empty());
            } else {
                assert_ne!(result.exit_code, 0);
                assert!(
                    result
                        .findings
                        .iter()
                        .any(|f| f.message.contains(&package) && f.message.contains(instead)),
                    "{host}: {:?}",
                    result.findings
                );
            }
        }
        let result = exact_cli::run(&["test".into()], app.path());
        assert_eq!(
            result.exit_code, 0,
            "{:?} {}",
            result.findings, result.result
        );
    }
}

#[test]
fn translation_needs_a_standalone_apple_provider() {
    let reader = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../modules/packages/translation/tests/reader");
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let manifest = app.join("app.json");
    let entry = app.join("app.contract");
    let source = fs::read_to_string(reader.join("app.contract")).unwrap();
    let mut config: serde_json::Value =
        serde_json::from_slice(&fs::read(reader.join("app.json")).unwrap()).unwrap();
    let refused = |host: &str| {
        let result = exact_cli::run(&["check".into(), host.into()], app);
        assert_ne!(result.exit_code, 0, "{host} accepted a missing provider");
        assert!(
            result.findings.iter().any(|f| {
                f.message.contains("@exact/translation") && f.message.contains("standalone")
            }),
            "{host}: {:?}",
            result.findings
        );
    };
    fs::write(&manifest, config.to_string()).unwrap();
    let collection = "type Note = { id: string }
collection notes: Note key id origin:
  order (id)
component App:";
    let list = "      list virtualized=true height=384 estimated-item-height=48:
        for note in notes:
          row height=48:
            text note.id
";
    fs::write(&entry, source.replace("component App:", collection) + list).unwrap();
    refused("macos");
    refused("ios");

    config["worlds"] = serde_json::json!({"world":"exact-game-plant-life"});
    fs::write(manifest, config.to_string()).unwrap();
    fs::write(
        entry,
        format!("{source}      canvas surface=world() width=40 height=32\n"),
    )
    .unwrap();
    let beside_world = exact_cli::run(&["check".into(), "ios".into()], app);
    assert_eq!(beside_world.exit_code, 0, "{:?}", beside_world.findings);
}

#[test]
fn seeded_the_capture_module_checks_for_windows_and_names_its_grant() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let run = |arguments: &str| {
        let arguments: Vec<_> = arguments.split(' ').map(String::from).collect();
        let out = exact_cli::run(&arguments, app);
        (out.verdict == Verdict::Pass, format!("{:?}", out.findings))
    };
    let manifest = r#"{
        "app": {"id": "example.capture", "name": "Capture"},
        "grants": ["device.global-shortcuts"],
        "host": {"windows": {"window": {"kind": "overlay", "keepRunning": true}}}
    }"#;
    fs::write(app.join("app.json"), manifest).unwrap();
    for module in ["global-shortcuts", "screen-capture"] {
        let (passed, said) = run(&format!("module install {module}"));
        assert!(passed, "{said}");
    }
    let page = include_str!("../../../host/windows/app/tests/fixtures/capture.contract");
    let guide = include_str!("../../../docs/site/pages/platforms/windows.md");
    assert!(guide.contains(page), "the guide has another page");
    fs::write(app.join("app.contract"), page).unwrap();
    let (passed, said) = run("check windows");
    assert!(!passed && said.contains("device.screen-capture"), "{said}");
    let manifest = fs::read_to_string(app.join("app.json")).unwrap();
    let shortcuts = r#""device.global-shortcuts""#;
    let both = format!(r#"{shortcuts}, "device.screen-capture""#);
    fs::write(app.join("app.json"), manifest.replace(shortcuts, &both)).unwrap();
    let (passed, said) = run("check windows");
    assert!(passed, "{said}");

    // The guide says how its region goes over the stills.
    let layer = include_str!("../../../host/windows/app/tests/fixtures/region.contract");
    assert!(guide.contains(layer), "the guide has another region");
    let region = layer.split_once("component Region").unwrap().1;
    let still = " press=pick(d.left, d.top, size):";
    let after = "            text `Pointer ";
    assert_eq!(
        (page.matches(still).count(), page.matches(after).count()),
        (1, 1)
    );
    let page = page
        .replace(
            "              button position",
            "              box position",
        )
        .replace(still, ":")
        .replace(after, &format!("            Region(size=size)\n{after}"));
    let page = format!("{page}\ncomponent Region{region}");
    fs::write(app.join("app.contract"), page).unwrap();
    let (passed, said) = run("check windows");
    assert!(passed, "{said}");
}

#[test]
fn seeded_the_shortcut_module_checks_for_windows_and_names_its_grant() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let write = |grants: &str| {
        let manifest = format!(
            r#"{{"app":{{"id":"example.show","name":"Show"}},"packages":["local/global-shortcuts"],"grants":[{grants}]}}"#
        );
        fs::write(app.join("app.json"), manifest).unwrap();
    };
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.show","name":"Show"}}"#,
    )
    .unwrap();
    let install = ["module", "install", "global-shortcuts"].map(String::from);
    let out = exact_cli::run(&install, app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let page = include_str!("../../../host/windows/app/tests/fixtures/shortcuts.contract");
    fs::write(app.join("app.contract"), page).unwrap();
    let check = |host: &str| {
        let out = exact_cli::run(&["check".into(), host.into()], app);
        (out.verdict == Verdict::Pass, format!("{:?}", out.findings))
    };
    let (passed, said) = check("windows");
    assert!(
        !passed && said.contains("device.global-shortcuts"),
        "{said}"
    );
    write(r#""device.global-shortcuts""#);
    let (passed, said) = check("windows");
    assert!(passed, "{said}");
    let (passed, said) = check("macos");
    assert!(
        !passed && said.contains("macos") && !said.contains("stream arguments"),
        "{said}"
    );
}

/// The article of the guide goes on after a finished sentence. It stays where it is after another
/// end, and after the end of a sentence that a press on Listen replaced.
#[test]
fn the_article_of_the_guide_advances_only_on_completion() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.article","name":"Article"}}"#,
    )
    .unwrap();
    let run = |arguments: &[&str]| {
        let arguments: Vec<_> = arguments.iter().map(|word| word.to_string()).collect();
        let out = exact_cli::run(&arguments, app);
        (
            out.verdict == Verdict::Pass,
            format!("{:?} {}", out.findings, out.result),
        )
    };
    let (passed, said) = run(&["module", "install", "speech-synthesis"]);
    assert!(passed, "{said}");
    let guide = include_str!("../../../modules/AUTHORING.md");
    let (_, reader) = guide.split_once("Save the `voiceURI`").unwrap();
    let (_, reader) = reader.split_once("```contract\n").unwrap();
    fs::write(
        app.join("app.contract"),
        reader.split_once("```").unwrap().0,
    )
    .unwrap();
    for host in ["ios", "macos", "android", "web"] {
        let (passed, said) = run(&["check", host]);
        assert!(passed, "{host}: {said}");
    }
    let (_, section) = guide
        .split_once("### Read an article sentence by sentence")
        .unwrap();
    let (_, page) = section.split_once("```contract\n").unwrap();
    let (page, _) = page.split_once("```").unwrap();
    let read = |page: &str| {
        fs::write(app.join("app.contract"), page).unwrap();
        run(&["test"])
    };
    let case = |name: &str, error: &str, then: &str| {
        format!(
            r#"test "{name}":
  answer call "speak" with {{"id": "a"}}
  answer call "speechSynthesisEnd" with {{"utterance": "a", "error": {error}}}
  defer call "speechSynthesisEnd"
  tap "Listen slowly"
  clock settle
  expect sent speak times == 1
  expect state line == 0
  release call "speechSynthesisEnd" times 1
  clock settle
{then}  expect no failures
"#
        )
    };
    let advances = "  expect sent speak times == 2
  expect state line == 1
  expect state pace == 0.6
  release call \"speechSynthesisEnd\" times 1
  clock settle
  expect sent speak times == 2
  expect state line == 0
";
    let stays = "  expect sent speak times == 1\n  expect state line == 0\n";
    // The end of "a" is successful but late: it arrives after the second press started "b".
    let restarted = |name: &str, press: &str, then: &str| {
        format!(
            r#"test "{name}":
  answer call "speak" with {{"id": "a"}}
  answer call "speechSynthesisEnd" with {{"utterance": "a", "error": null}}
  defer call "speechSynthesisEnd"
  tap "Listen"
  clock settle
  answer call "speak" with {{"id": "b"}}
  answer call "speechSynthesisEnd" with {{"utterance": "b", "error": null}}
{press}  tap "Listen slowly"
  clock settle
  release call "speechSynthesisEnd" times 1
  clock settle
  expect sent speak times == 2
  expect state line == 0
{then}"#
        )
    };
    let restarts = "  release call \"speechSynthesisEnd\" times 1
  clock settle
  expect sent speak times == 3
  expect state line == 1
  expect state pace == 0.6
  expect no failures
";
    let tests = case("finished", "null", advances)
        + &case("stopped", r#""interrupted""#, stays)
        + &restarted("late, after the new ID", "", restarts)
        + &restarted(
            "late, before the new ID",
            "  defer call \"speak\"\n",
            &format!("  release call \"speak\"\n  clock settle\n{restarts}"),
        )
        + &restarted(
            "late, and the new voice fails",
            "  fail call \"speak\" as unavailable times 1\n",
            "",
        );
    fs::write(app.join("app.test.contract"), tests).unwrap();
    for host in ["ios", "macos", "android", "web"] {
        fs::write(app.join("app.contract"), page).unwrap();
        let (passed, said) = run(&["check", host]);
        assert!(passed, "{host}: {said}");
    }
    let (passed, said) = read(page);
    assert!(passed, "{said}");
    for (from, to) in [
        (" && end.error == none:", ":"),
        ("reading is Ok && ", ""),
        ("reading is Ok && ", "!pending(reading) && "),
        (" && reading?.id == some(end.utterance)", ""),
        ("read(line + 1, pace)", "read(line, pace)"),
    ] {
        assert_eq!(page.matches(from).count(), 1, "{from}");
        assert!(!read(&page.replace(from, to)).0, "{to} went unnoticed");
    }
}

#[test]
fn installed_gamepad_lists_shortcuts_only_on_hosts_with_a_reader() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.cards","name":"Cards"},"web_shortcuts":{}}"#,
    )
    .unwrap();
    let out = exact_cli::run(&["module", "install", "gamepad"].map(String::from), app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let card = include_str!("../../../modules/schema/src/local/install/gamepad/card.contract");
    // Test the module refusal independently of the shortcut attribute.
    let keyboard = card.replace("3 GamepadA", "3").replace("4 GamepadB", "4");
    for host in ["ios", "macos", "web", "android", "linux", "windows"] {
        let supported = matches!(host, "ios" | "macos" | "web");
        fs::write(
            app.join("app.contract"),
            if supported { card } else { &keyboard },
        )
        .unwrap();
        let out = exact_cli::run(&["check".into(), host.into()], app);
        if supported {
            assert_eq!(out.verdict, Verdict::Pass, "{host}: {:?}", out.findings);
        } else {
            assert!(
                out.findings
                    .iter()
                    .any(|d| d.message.contains("local/gamepad")
                        && d.message.contains("gamepadShortcuts")
                        && d.message.contains("without hints")),
                "{host}: {:?}",
                out.findings
            );
        }
    }
}

#[test]
fn installed_audio_and_midi_check_on_each_playback_host() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let manifest = app.join("app.json");
    fs::write(
        &manifest,
        r#"{"app":{"id":"example.practice","name":"Practice"}}"#,
    )
    .unwrap();
    fs::write(app.join("samples.json"), r#"["AAA="]"#).unwrap();
    let install = |module: &str, source: &str| {
        let out = exact_cli::run(&["module".into(), "install".into(), module.into()], app);
        assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
        fs::write(app.join("app.contract"), source).unwrap();
    };
    let check = |module: &str| {
        for host in ["ios", "android", "web", "macos", "windows", "linux"] {
            let out = exact_cli::run(&["check".into(), host.into()], app);
            if matches!(host, "ios" | "android" | "web") {
                assert_eq!(out.verdict, Verdict::Pass, "{host}: {:?}", out.findings);
            } else {
                assert!(
                    out.findings
                        .iter()
                        .any(|d| d.message.contains("contract-module-target-unsupported")
                            && d.message.contains(&format!("modules/{module}/{host}/"))),
                    "{host}: {:?}",
                    out.findings
                );
            }
        }
    };
    install(
        "audio",
        include_str!("../../../modules/schema/src/local/install/audio/practice.contract"),
    );
    check("audio");
    install(
        "midi",
        include_str!("../../../modules/schema/src/local/install/midi/play-along.contract"),
    );
    for host in ["ios", "android", "web"] {
        let out = exact_cli::run(&["check".into(), host.into()], app);
        assert_ne!(out.verdict, Verdict::Pass, "{host}: no grant");
        assert!(
            out.findings
                .iter()
                .any(|d| d.message.contains("device.midi")),
            "{host}: {:?}",
            out.findings
        );
    }
    let mut doc: serde_json::Value = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    doc["grants"] = serde_json::json!(["device.midi"]);
    fs::write(&manifest, doc.to_string()).unwrap();
    check("midi");

    // The example keeps a note that comes before the first reading of the clock.
    fs::write(
        app.join("app.test.contract"),
        r#"test "an early note gets its place in the take":
  answer call "openMidi" with "granted"
  answer call "scheduleSounds" with 1
  answer call "transportTime" with {"take": 1, "timeMs": 0, "startClockMs": null}
  answer call "readMidi" with {"inputs": [{"id": "p", "name": "Piano", "connected": true}], "notes": [{"input": "p", "channel": 1, "note": 60, "velocity": 64, "down": true, "clockMs": 9812.25}], "missed": 0}
  tap "Play"
  tap "Open MIDI"
  clock +50
  answer call "readMidi" with {"inputs": [{"id": "p", "name": "Piano", "connected": false}], "notes": [], "missed": 0}
  expect tree missing "note-0"
  answer call "transportTime" with {"take": 1, "timeMs": 60, "startClockMs": 9300}
  clock +50
  expect text "note-0" == "Note 60 at 512 ms"
  expect tree missing "note-1"
  answer call "connectInput" with false
  tap "Connect Piano"
  clock settle
  expect state status == "Could not connect"
  expect no failures
"#,
    )
    .unwrap();
    let out = exact_cli::run(&["test".into()], app);
    assert_eq!(
        out.verdict,
        Verdict::Pass,
        "{:?} {}",
        out.findings,
        out.result
    );
}

#[test]
fn an_installed_microphone_checks_on_android_and_the_web() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let write = |name: &str, text: &str| fs::write(app.join(name), text).unwrap();
    let run = |arguments: &str| {
        let arguments: Vec<_> = arguments.split(' ').map(String::from).collect();
        let out = exact_cli::run(&arguments, app);
        let said = format!("{:?} {}", out.findings, out.result);
        (out.verdict == Verdict::Pass, said)
    };
    write(
        "app.json",
        r#"{"app":{"id":"example.clap","name":"Clap"},"android":{"permissions":["android.permission.RECORD_AUDIO"]}}"#,
    );
    write("samples.json", r#"["AAA="]"#);
    for module in ["audio", "microphone"] {
        let (passed, said) = run(&format!("module install {module}"));
        assert!(passed, "{said}");
    }
    write(
        "app.contract",
        include_str!("../../../modules/schema/src/local/install/microphone/clap-along.contract"),
    );
    write(
        "app.ts",
        include_str!("../../../modules/schema/src/local/install/microphone/clap-along.ts"),
    );
    for host in ["android", "web"] {
        let (passed, said) = run(&format!("check {host}"));
        assert!(!passed && said.contains("media.microphone"), "{said}");
    }
    let manifest = fs::read_to_string(app.join("app.json")).unwrap();
    let mut manifest: serde_json::Value = serde_json::from_str(&manifest).unwrap();
    manifest["grants"] = serde_json::json!(["media.microphone"]);
    write("app.json", &manifest.to_string());
    for host in ["android", "web"] {
        let (passed, said) = run(&format!("check {host}"));
        assert!(passed, "{host}: {said}");
    }
    for (host, works) in [
        ("ios", "On iOS, `local/midi` hears a keyboard"),
        ("macos", "On macOS, `@exact/media` records a finished clip."),
        ("windows", "This host has no microphone input."),
        ("linux", "This host has no microphone input."),
    ] {
        let (passed, said) = run(&format!("check {host}"));
        assert!(
            !passed && said.contains("Remove `local/microphone`"),
            "{host}: {said}"
        );
        assert!(
            said.contains("has one for Android and the web"),
            "{host}: {said}"
        );
        assert!(said.contains(works), "{host}: {said}");
    }

    // At 8000 samples in a second, the only loud one of these three comes 0.125 ms after the first.
    write(
        "app.test.contract",
        r#"test "a clap gets its place in the take":
  answer call "openMicrophone" with "granted"
  answer call "scheduleSounds" with 1
  answer call "transportTime" with {"take": 1, "timeMs": 0, "startClockMs": null}
  answer call "readMicrophone" with {"samples": "AAAAAM3MTD8AAAAA", "sampleRate": 8000, "clockMs": 9812.25, "repeated": 0, "missed": 0, "state": "listening"}
  tap "Play"
  tap "Listen"
  clock +50
  expect text "status" == "listening"
  expect tree missing "clap-0"
  answer call "transportTime" with {"take": 1, "timeMs": 60, "startClockMs": 9300}
  answer call "readMicrophone" with {"samples": "", "sampleRate": 8000, "clockMs": null, "repeated": 0, "missed": 5, "state": "paused"}
  clock +50
  expect text "clap-0" == "Clap at 512 ms"
  expect tree missing "clap-1"
  expect text "status" == "Samples missed: 5"
  expect no failures
"#,
    );
    let (passed, said) = run("test");
    assert!(passed, "{said}");
}

#[test]
fn installed_documents_edit_text_on_apple_and_android_and_folders_on_android() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let write = |name: &str, text: &str| fs::write(app.join(name), text).unwrap();
    write(
        "app.json",
        r#"{"app":{"id":"example.editor","name":"Editor"}}"#,
    );
    let run = |words: &[&str]| {
        let words: Vec<_> = words.iter().map(|w| w.to_string()).collect();
        let out = exact_cli::run(&words, app);
        let said = format!("{:?} {}", out.findings, out.result);
        (out.verdict == Verdict::Pass, said)
    };
    let (passed, said) = run(&["module", "install", "documents"]);
    assert!(passed, "{said}");
    let text = include_str!("../../../modules/schema/src/local/install/documents/text.contract");
    write("app.contract", text);
    for host in ["android", "ios", "macos"] {
        let (passed, said) = run(&["check", host]);
        assert!(
            !passed && said.contains("storage.documents"),
            "{host}: {said}"
        );
    }
    write(
        "app.json",
        r#"{"app":{"id":"example.editor","name":"Editor"},"packages":["local/documents"],"grants":["storage.documents"]}"#,
    );
    for host in ["android", "ios", "macos"] {
        let (passed, said) = run(&["check", host]);
        assert!(passed, "{host}: {said}");
    }
    write(
        "app.contract",
        include_str!("../../../modules/schema/src/local/install/documents/editor.contract"),
    );
    let (passed, said) = run(&["check", "android"]);
    assert!(passed, "{said}");
    for host in ["ios", "macos", "web", "linux", "windows"] {
        let (passed, said) = run(&["check", host]);
        let named = said.contains("contract-module-target-unsupported")
            && said.contains("local/documents")
            && said.contains(&format!("`{host}`"));
        if matches!(host, "ios" | "macos") {
            assert!(
                said.contains("addDocument") && said.contains("openDocuments"),
                "{said}"
            );
        }
        assert!(!passed && named, "{host}: {said}");
    }

    let document = |id: &str, folder: bool, access: &str| serde_json::json!({"id": id, "name": id, "mime": "", "folder": folder, "access": access, "size": null, "modifiedMs": null});
    let note = document("note.md", false, "readwrite");
    let gone = document("old.md", false, "none");
    let notes = document("Notes", true, "readwrite");
    write(
        "app.test.contract",
        &format!(
            r#"test "a file is saved in place and a cancelled picker changes nothing":
  answer call "keptDocuments" with [{gone}]
  answer call "openDocuments" with [{note}]
  answer call "readText" with "old"
  clock +5
  expect text "recent-0" == "Kept: old.md (none)"
  tap "Open"
  expect text "file" == "note.md (readwrite)"
  expect state draft == "old"
  answer call "writeText" with true
  tap "Save"
  expect text "status" == "Saved"
  answer call "openDocuments" with []
  tap "Open"
  expect text "file" == "note.md (readwrite)"
  expect no failures

test "a folder is listed and kept":
  answer call "keptDocuments" with []
  answer call "openFolder" with [{notes}]
  answer call "listFolder" with {{"documents": [{note}], "loading": false}}
  answer call "keepDocument" with "full"
  tap "Folder"
  expect text "document-0" == "note.md"
  tap "Keep folder"
  expect text "kept" == "full"
  expect no failures
"#
        ),
    );
    let (passed, said) = run(&["test"]);
    assert!(passed, "{said}");
}

/// The page of the guide. `exact-linux` runs it too.
#[test]
fn the_process_module_checks_for_linux_and_compares_each_program_with_the_grant() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let write_for = |hosts: &str, grants: &str| {
        let manifest = format!(
            r#"{{"app":{{"id":"example.site","name":"Site"}},"host":{{{hosts}}},"packages":["local/process"],"grants":[{grants}]}}"#
        );
        fs::write(app.join("app.json"), manifest).unwrap();
    };
    let write = |grants: &str| write_for("", grants);
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.site","name":"Site"}}"#,
    )
    .unwrap();
    let install = ["module", "install", "process"].map(String::from);
    let out = exact_cli::run(&install, app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let guide = include_str!("../../../modules/AUTHORING.md");
    let (_, section) = guide.split_once("## Run a command-line tool\n").unwrap();
    let (_, page) = section.split_once("```contract\n").unwrap();
    let (page, rest) = page.split_once("```").unwrap();
    let ran = include_str!("../../../modules/schema/src/local/install/process/build.contract");
    assert_eq!(page, ran);
    let (_, sums) = rest.split_once("```contract\n").unwrap();
    let (sums, _) = sums.split_once("```").unwrap();
    let ran = include_str!("../../../modules/schema/src/local/install/process/sums.contract");
    assert_eq!(sums, ran);
    let check = |page: &str, host: &str| {
        fs::write(app.join("app.contract"), page).unwrap();
        let words = format!("check {host}");
        let words: Vec<_> = words.split_whitespace().map(String::from).collect();
        let out = exact_cli::run(&words, app);
        (out.verdict == Verdict::Pass, format!("{:?}", out.findings))
    };
    for (grants, remedy) in [
        ("", "as in `process.run git node`"),
        (r#""process.run""#, "as in `process.run git node`"),
        (r#""process.run git""#, "Add `node` to `process.run git`"),
        (r#""process.run node""#, "Add `git` to `process.run node`"),
        (
            r#""process.run node","process.run /usr/bin/git""#,
            "Add `git` to",
        ),
    ] {
        write(grants);
        let (passed, said) = check(page, "linux");
        assert!(!passed && said.contains(remedy), "{grants}: {said}");
    }
    write(r#""process.run git","process.run node""#);
    let (passed, said) = check(page, "linux");
    assert!(passed, "{said}");
    // A write names the program too.
    let other = sums.replacen(r#"command="bc""#, r#"command="git""#, 1);
    let (passed, said) = check(&other, "linux");
    assert!(!passed && said.contains("Add `bc` to"), "{said}");
    write(r#""process.run bc""#);
    let (passed, said) = check(sums, "linux");
    assert!(passed, "{said}");
    write(r#""process.run git","process.run node""#);
    let computed = page.replace(r#"command="git""#, r#"command=folder + "/git""#);
    assert_ne!(computed, page);
    let (passed, said) = check(&computed, "linux");
    assert!(passed, "{said}");
    for (host, instead) in [
        ("macos", "with `Process`"),
        ("windows", "with `std::process::Command`"),
        ("ios", "on a server"),
        ("android", "on a server"),
        ("web", "on a server"),
    ] {
        let (passed, said) = check(page, host);
        assert!(
            !passed && said.contains("runs programs on Linux") && said.contains(instead),
            "{host}: {said}"
        );
        // A host that never runs the module needs no grant for it.
        for grants in ["", r#""process.run git""#] {
            write(grants);
            let (passed, said) = check(page, host);
            assert!(!passed && said.contains("runs programs on Linux"), "{said}");
            assert!(!said.contains("manifest-grant-missing"), "{host}: {said}");
        }
        write(r#""process.run git","process.run node""#);
    }
    // Without a host in the command, those of app.json count.
    let widens = "Add `node` to `process.run git`";
    write_for(r#""macos":{}"#, r#""process.run git""#);
    let (passed, said) = check(page, "");
    assert!(!passed && said.contains("runs programs on Linux"), "{said}");
    assert!(!said.contains(widens), "{said}");
    write_for(r#""linux":{},"macos":{}"#, r#""process.run git""#);
    let (passed, said) = check(page, "");
    assert!(!passed && said.contains(widens), "{said}");
}

#[test]
fn group_storage_needs_the_named_grant_and_the_matching_signature() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    let manifest = app.join("app.json");
    let group = "group.org.example.shared";
    let grant = format!("group:{group}/");
    let mut doc = serde_json::json!({"app":{"id":"org.example.sleep","name":"Sleep"},
        "grants":[grant], "host":{"ios":{"appGroups":[group]}}});
    fs::write(&manifest, doc.to_string()).unwrap();
    let run = |args: &[&str]| {
        exact_cli::run(&args.iter().map(|s| s.to_string()).collect::<Vec<_>>(), app)
    };
    let out = run(&["module", "install", "group-storage"]);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    fs::write(
        app.join("app.contract"),
        r#"use writeText from "local/group-storage"

component App:
  resource goal = readGoal() as shape string
  mutation saved as shape bool
  action save:
    send saved = writeText(name="goal", value="405")
  view:
    column:
      text goal
      button "Save" press=save
"#,
    )
    .unwrap();
    fs::write(
        app.join("app.ts"),
        r#"import { readText } from "local/group-storage";
export async function readGoal(): Promise<string> {
  return await readText({name: "goal"});
}
"#,
    )
    .unwrap();
    let check = |host| run(&["check", host]);
    let out = check("ios");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    for host in ["macos", "web", "android", "linux", "windows"] {
        let out = check(host);
        let reason = format!("{:?}", out.findings);
        assert_ne!(out.verdict, Verdict::Pass, "{host}");
        assert!(reason.contains(group), "{host}: {reason}");
    }
    doc = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    let mut mac = doc.clone();
    mac["host"]["macos"] = serde_json::json!({"appGroups":[group]});
    fs::write(&manifest, mac.to_string()).unwrap();
    let out = check("macos");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let build = |extra: &[&str]| {
        let args = [&["build", "macos", "--release", "--plan"][..], extra].concat();
        let out = run(&args);
        assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
        out.result
    };
    let plan = build(&["--unsigned"]);
    assert_eq!(plan["state"], "prepared", "{plan}");
    assert!(plan["entitlements"].as_str().unwrap().contains(
        "<key>com.apple.security.application-groups</key><array><string>group.org.example.shared</string></array>"
    ), "{plan}");
    let blocked = build(&[]);
    assert_eq!(blocked["state"], "blocked");
    assert!(blocked["blockers"]
        .to_string()
        .contains("provisioning profile"));
    let team = "ABC1234567.org.example.shared";
    mac["host"]["macos"]["appGroups"][0] = team.into();
    fs::write(&manifest, mac.to_string()).unwrap();
    let why = format!("{:?}", check("macos").findings);
    assert!(
        why.contains(group) && why.contains("host.macos.appGroups"),
        "{why}"
    );
    for field in ["/host/ios/appGroups/0", "/grants/0"] {
        let mut wrong = doc.clone();
        *wrong.pointer_mut(field).unwrap() = serde_json::json!("group.org.example.other");
        fs::write(&manifest, wrong.to_string()).unwrap();
        let out = check("ios");
        let reason = format!("{:?}", out.findings);
        assert_ne!(out.verdict, Verdict::Pass, "{field}");
        assert!(
            reason.contains(group)
                && reason.contains(if field.starts_with("/host") {
                    "host.ios.appGroups"
                } else {
                    "grants"
                }),
            "{reason}"
        );
    }
    fs::rename(app.join("modules/group-storage"), app.join("original")).unwrap();
    mac.as_object_mut().unwrap().remove("packages");
    mac["grants"][0] = format!("group:{team}/").into();
    fs::write(&manifest, mac.to_string()).unwrap();
    let install = run(&["module", "install", "group-storage"]);
    assert_eq!(install.verdict, Verdict::Pass, "{:?}", install.findings);
    let out = check("macos");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let ios = format!("{:?}", check("ios").findings);
    assert!(ios.contains(team) && ios.contains("require macOS"), "{ios}");
    for flags in [&[][..], &["--unsigned"]] {
        let plan = build(flags);
        assert_eq!(plan["state"], "blocked");
        let why = plan["blockers"].to_string();
        assert!(
            why.contains(team) && why.contains("--sign-identity"),
            "{why}"
        );
    }
    #[cfg(target_os = "macos")]
    let signing_refusal = |args: &[&str], flag: &str| {
        let out = run(args);
        let finding = &out.findings[0];
        assert_eq!(finding.id, "build.signing-unavailable", "{finding:?}");
        let exact_diag::Action::Command { argv } = &finding.fixes[0].action else {
            panic!("{finding:?}");
        };
        assert!(argv.starts_with(&["exact".into(), "build".into(), "macos".into()]));
        assert!(argv.iter().any(|arg| arg == flag), "{argv:?}");
        finding.message.clone()
    };
    #[cfg(target_os = "macos")]
    for args in [["dev", "macos", "--once"], ["build", "macos", "--release"]] {
        assert!(signing_refusal(&args, "--sign-identity").contains(team));
    }
    let plan = build(&["--sign-identity", "Example"]);
    assert_eq!(plan["state"], "prepared", "{plan}");
    assert!(
        plan["entitlements"]
            .as_str()
            .unwrap()
            .contains(&format!("<string>{team}</string>")),
        "{plan}"
    );
    mac = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    mac["host"]["macos"]["appGroups"] = serde_json::json!([team, group]);
    fs::write(&manifest, mac.to_string()).unwrap();
    let blocked = build(&[]);
    assert!(
        blocked["blockers"][0].as_str().unwrap().contains(group),
        "{blocked}"
    );
    #[cfg(target_os = "macos")]
    assert_eq!(
        blocked["blockers"][0],
        signing_refusal(&["build", "macos", "--release"], "--unsigned")
    );
    mac["host"]["macos"]["appGroups"] = serde_json::json!([team, group, "XYZ1234567.other"]);
    fs::write(&manifest, mac.to_string()).unwrap();
    let blocked = build(&["--unsigned"]);
    assert!(blocked.get("steps").is_none(), "{blocked}");
    assert!(
        blocked["blockers"].to_string().contains("one signing team"),
        "{blocked}"
    );
}

#[cfg(target_os = "macos")]
#[test]
fn group_files_replace_whole_values_and_refuse_links() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"grants":["group:group.org.example.shared/"]}"#,
    )
    .unwrap();
    let out = exact_cli::run(
        &["module".into(), "install".into(), "group-storage".into()],
        app,
    );
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    let source = app.join("test.swift");
    let mut code = fs::read_to_string(app.join("modules/group-storage/macos/Files.swift")).unwrap();
    code.push_str(
        r#"
let teamGroup = "ABC1234567.shared"
let registered = "group.org.example.shared"
let groups = [teamGroup, registered]
precondition(allowsGroup(teamGroup, "ABC1234567", groups, false))
precondition(!allowsGroup(teamGroup, "XYZ1234567", groups, true))
precondition(!allowsGroup(teamGroup, nil, groups, true))
precondition(!allowsGroup(teamGroup, "ABC1234567", [], true))
precondition(!allowsGroup(registered, "", groups, true))
precondition(!allowsGroup(registered, "ABC1234567", groups, false))
precondition(allowsGroup(registered, "ABC1234567", groups, true))
do {
  _ = try GroupFiles.shared()
  fatalError("An unsigned provider opened an App Group")
} catch {
  precondition(error.localizedDescription.contains("Sign the Mac app"), error.localizedDescription)
}
let root = URL(fileURLWithPath: CommandLine.arguments[1])
let files = try GroupFiles(root)
let a = Data(repeating: 0, count: 65536)
let b = Data(repeating: 255, count: 65537)
try files.write("goal", a)
DispatchQueue.concurrentPerform(iterations: 24) { i in
  try! files.write("goal", i.isMultiple(of: 2) ? a : b)
  let value = try! files.read("goal")
  precondition(value == a || value == b)
}
try files.write("goal", b)
precondition((try? files.readText("goal")) == nil)
try files.write("goal", Data("café".utf8))
precondition((try? files.readText("goal")) == "café")
let dir = root.appendingPathComponent("ExactFiles")
let outside = root.appendingPathComponent("outside")
try a.write(to: outside)
let fm = FileManager.default
try fm.createSymbolicLink(at: dir.appendingPathComponent("link"), withDestinationURL: outside)
try fm.linkItem(at: outside, to: dir.appendingPathComponent("hard"))
for name in ["link", "hard", "..", "", "a/b", "../outside", "/outside", "x\0y", ".hidden", "a\\b"] {
  precondition((try? files.read(name)) == nil)
  precondition((try? files.write(name, b)) == nil)
  precondition((try? files.remove(name)) == nil)
}
precondition((try? files.list()) == ["goal"])
precondition((try? files.remove("goal")) == true)
precondition((try? files.remove("goal")) == false)
try fm.moveItem(at: dir, to: root.appendingPathComponent("moved"))
try fm.createSymbolicLink(at: dir, withDestinationURL: root)
precondition((try? GroupFiles(root)) == nil)
"#,
    );
    fs::write(&source, code).unwrap();
    let result = std::process::Command::new("xcrun")
        .arg("swift")
        .arg(source)
        .arg(app)
        .output()
        .unwrap();
    assert!(
        result.status.success(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
}

#[test]
fn fit_caption_checks_the_dashboard_providers() {
    let app = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../contract/reference/docs/patterns/dashboard/chart");
    for host in ["ios", "macos", "android", "web", "linux", "windows"] {
        let out = exact_cli::run(&["check".into(), host.into()], &app);
        if matches!(host, "linux" | "windows") {
            assert!(
                out.findings.iter().any(|d| {
                    d.message.contains("local/fit-caption")
                        && d.message.contains(r#"text "24" aria-hidden=true"#)
                }),
                "{host}: {:?}",
                out.findings
            );
        } else {
            assert_eq!(out.verdict, Verdict::Pass, "{host}: {:?}", out.findings);
        }
    }
}

#[test]
fn installed_scenes_require_ios() {
    let tmp = tempfile::tempdir().unwrap();
    let app = tmp.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"example.cards","name":"Cards"}}"#,
    )
    .unwrap();
    let out = exact_cli::run(&["module", "install", "scenes"].map(String::from), app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    fs::write(
        app.join("app.contract"),
        include_str!("../../../modules/schema/src/local/install/scenes/cards.contract"),
    )
    .unwrap();
    for host in ["ios", "macos", "web", "android", "linux", "windows"] {
        let out = exact_cli::run(&["check".into(), host.into()], app);
        if host == "ios" {
            assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
        } else {
            assert!(
                out.findings
                    .iter()
                    .any(|d| d.message.contains("local/scenes")
                        && d.message.contains("requestScene")
                        && d.message.contains("openWindow")),
                "{host}: {:?}",
                out.findings
            );
        }
    }
}

#[test]
fn window_resize_finishes_without_another_size() {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let manifest = app.join("app.json");
    fs::write(
        &manifest,
        r#"{"app":{"id":"example.reader","name":"Reader"}}"#,
    )
    .unwrap();
    let run = |args: &[&str]| {
        let args: Vec<_> = args.iter().map(|s| s.to_string()).collect();
        exact_cli::run(&args, app)
    };
    let install = run(&["module", "install", "window-resize"]);
    assert_eq!(install.verdict, Verdict::Pass, "{:?}", install.findings);
    let page =
        include_str!("../../../modules/schema/src/local/install/window-resize/reader.contract");
    assert!(include_str!("../../../docs/site/pages/windows.md").contains(page));
    fs::write(app.join("app.contract"), page).unwrap();
    for host in ["ios", "web", "android", "linux", "windows"] {
        let out = run(&["check", host]);
        let remedy = if host == "ios" {
            "host.ios.minimumOS"
        } else {
            "exactViewport"
        };
        assert!(
            out.verdict != Verdict::Pass
                && out
                    .findings
                    .iter()
                    .any(|d| { d.message.contains("windowResize") && d.message.contains(remedy) }),
            "{host}: {:?}",
            out.findings
        );
    }
    let mut doc: serde_json::Value = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    for (minimum, verdict) in [("25.9", Verdict::Findings), ("26.0", Verdict::Pass)] {
        doc["host"] = serde_json::json!({"ios":{"minimumOS":minimum},"macos":{}});
        fs::write(&manifest, doc.to_string()).unwrap();
        let out = run(&["check", "ios"]);
        assert_eq!(out.verdict, verdict, "{minimum}: {:?}", out.findings);
        assert_eq!(
            verdict == Verdict::Pass,
            !out.findings
                .iter()
                .any(|d| d.message.contains("windowResize needs iOS 26 or later")),
            "{minimum}: {:?}",
            out.findings
        );
    }
    let out = run(&["check", "macos"]);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    fs::write(app.join("app.test.contract"), r#"test "release after a pause":
  answer events "drag" with [at 0 {"active":false,"completed":0}, at 1 {"active":true,"completed":0}, at 3002 {"active":false,"completed":1}]
  size 800x600
  clock +1
  resize 640x600
  clock +3000
  expect text "status" == "Resizing"
  expect state thumbnails == 0
  clock +1
  expect text "status" == "Ready"
  clock settle
  expect state thumbnails == 1
  resize 800x600
  expect state thumbnails == 1
  expect no failures
"#).unwrap();
    let out = run(&["test", "--target", "ios", "--target", "macos"]);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
}

#[test]
fn seeded_focused_text_needs_both_grants_and_a_mac() {
    check_mac_shortcut(
        "desktop-accessibility",
        "focusedTextContext",
        include_str!(
            "../../../modules/schema/src/local/install/desktop-accessibility/example.contract"
        ),
        &["device.desktop-accessibility", "device.global-shortcuts"],
    );
}

#[test]
fn seeded_shortcut_holds_need_a_mac_and_a_grant() {
    check_mac_shortcut(
        "shortcut-holds",
        "shortcutHolds",
        include_str!("../../../modules/schema/src/local/install/shortcut-holds/example.contract"),
        &["device.global-shortcuts"],
    );
}

fn check_mac_shortcut(name: &str, operation: &str, page: &str, grants: &[&str]) {
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    let manifest = app.join("app.json");
    let mut doc = serde_json::json!({"app":{"id":"example.dictation","name":"Dictation"}});
    fs::write(&manifest, doc.to_string()).unwrap();
    let install = ["module", "install", name].map(String::from);
    let out = exact_cli::run(&install, app);
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    assert!(include_str!("../../../modules/AUTHORING.md").contains(page));
    fs::write(app.join("app.contract"), page).unwrap();
    doc = serde_json::from_slice(&fs::read(&manifest).unwrap()).unwrap();
    let check = |host: &str| exact_cli::run(&["check".into(), host.into()], app);
    for &missing in grants {
        let given: Vec<_> = grants.iter().copied().filter(|&g| g != missing).collect();
        doc["grants"] = serde_json::json!(given);
        fs::write(&manifest, doc.to_string()).unwrap();
        let out = check("macos");
        assert_ne!(out.verdict, Verdict::Pass);
        assert!(
            format!("{:?}", out.findings).contains(missing),
            "{:?}",
            out.findings
        );
    }
    doc["grants"] = serde_json::json!(grants);
    fs::write(&manifest, doc.to_string()).unwrap();
    let out = check("macos");
    assert_eq!(out.verdict, Verdict::Pass, "{:?}", out.findings);
    for host in ["web", "ios", "android", "linux", "windows"] {
        let out = check(host);
        let why = format!("{:?}", out.findings);
        assert_ne!(out.verdict, Verdict::Pass, "{host}");
        assert!(
            why.contains(operation) && why.contains("macos"),
            "{host}: {why}"
        );
    }
}
