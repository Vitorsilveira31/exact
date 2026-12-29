use super::*;

fn dev_ios_fixture() -> TempDir {
    use std::os::unix::fs::PermissionsExt;

    let dir = TempDir::new().unwrap();
    let app = dir.path();
    make_app_with_domains(app, &[]);
    fs::write(
        app.join("app.contract"),
        r#"component App:
  state got = ""
  action took(e: DragEvent):
    got = "dropped"
  view:
    view drop=took dropAccept="x-exact/item" aria-label="Slot":
      text got
"#,
    )
    .unwrap();
    let xcrun = app.join("xcrun");
    fs::write(
        &xcrun,
        r#"#!/bin/sh
test "$*" = "simctl list devices available -j" || exit 1
echo '{"devices":{"SimRuntime.iOS-18-0":[{"udid":"probe","name":"iPhone"}]}}'
"#,
    )
    .unwrap();
    fs::set_permissions(xcrun, fs::Permissions::from_mode(0o755)).unwrap();

    dir
}

fn dev_ios(app: &Path, sim: &str) -> Command {
    let mut dev = Command::new(exact_bin());
    dev.current_dir(app)
        .env_remove("EXACT_TOOLCHAIN_ROOT")
        .env("EXACT_APPLE_TOOLS", app)
        .env("CARGO_NET_OFFLINE", "true")
        // An empty Cargo cache refuses the resident host build without Xcode or the network.
        .env("CARGO_HOME", app.join(".exact/cargo"))
        .args(["dev", "ios", "--sim", sim, "--json"]);
    dev
}

#[test]
fn dev_ios_once_reaches_the_resident_build_for_a_native_drop_target() {
    let dir = dev_ios_fixture();
    let app = dir.path();
    fs::create_dir(app.join(".exact")).unwrap();
    let saved = app.join(".exact/simulator");
    fs::write(&saved, "previous\n").unwrap();

    let output = dev_ios(app, "probe").arg("--once").output().unwrap();
    let result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
    assert_eq!(output.status.code(), Some(3), "{result}");
    let finding = &result["findings"][0];
    assert_eq!(finding["id"], "dev.refused");
    assert!(finding["expected"].is_null());
    let message = finding["message"].as_str().unwrap();
    assert!(message.contains("cargo fetch --locked"), "{message}");
    assert_eq!(fs::read_to_string(saved).unwrap(), "previous\n");
    assert!(!app.join(".exact/dev-web").exists());
}

#[test]
fn dev_ios_once_preserves_the_simulator_selection_hint() {
    let dir = dev_ios_fixture();
    let output = dev_ios(dir.path(), "missing")
        .arg("--once")
        .output()
        .unwrap();
    let result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
    assert_eq!(output.status.code(), Some(3), "{result}");
    let finding = &result["findings"][0];
    assert_eq!(finding["id"], "dev.refused");
    assert_eq!(finding["expected"], "--sim <udid|name>");
    let message = finding["message"].as_str().unwrap();
    assert!(
        message.ends_with("These are available:\n  - iPhone (iOS 18.0, probe)"),
        "{message}"
    );
    assert!(!dir.path().join(".exact/simulator").exists());
}

#[test]
fn dev_ios_selects_a_simulator_for_the_meter_provider() {
    let dir = dev_ios_fixture();
    let app = dir.path();
    let created = Command::new(exact_bin())
        .current_dir(app)
        .args(["module", "new", "meter"])
        .output()
        .unwrap();
    assert!(created.status.success(), "{created:?}");
    let guide = include_str!("../../../modules/AUTHORING.md");
    let start = guide.find("use read from \"local/meter\"").unwrap();
    let (source, _) = guide[start..].split_once("```").unwrap();
    fs::write(app.join("app.contract"), source).unwrap();
    for once in [false, true] {
        let mut command = dev_ios(app, "missing");
        if once {
            command.arg("--once");
        }
        let output = command.args(["--port", "0"]).output().unwrap();
        let result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        assert_eq!(output.status.code(), Some(3), "{result}");
        let message = result["findings"][0]["message"].as_str().unwrap();
        assert!(message.contains("simulator matches `missing`"), "{message}");
        assert!(!app.join(".exact/dev-web").exists()); // No web build.
    }
}

#[test]
fn dev_ios_names_the_setting_that_cannot_join_a_module() {
    let dir = dev_ios_fixture();
    let app = dir.path();
    let created = Command::new(exact_bin())
        .current_dir(app)
        .args(["module", "new", "meter"])
        .output()
        .unwrap();
    assert!(created.status.success(), "{created:?}");
    let source = r#"use read from "local/meter"
routes nav:
  home "/"
  log "/log"
component App:
  mutation answer as shape string
  action start:
    send answer = read()
  action follow(url: string):
    nav = go(nav, url)
  view:
    main navigationKey=`${top(nav).id}` navigate=follow:
      button "Read" press=start
"#;
    fs::write(app.join("app.contract"), source).unwrap();
    let file = app.join("app.json");
    let base: serde_json::Value = serde_json::from_slice(&fs::read(&file).unwrap()).unwrap();
    let dev = |key: &str, value: serde_json::Value| {
        let mut manifest = base.clone();
        manifest[key] = value;
        fs::write(&file, manifest.to_string()).unwrap();
        let output = dev_ios(app, "missing").arg("--once").output().unwrap();
        let mut result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        result["findings"][0].take()
    };
    for (key, value) in [
        (
            "shortcuts",
            serde_json::json!([{"name": "Log a trip", "url": "/log"}]),
        ),
        ("start_url", serde_json::json!("/log")),
        ("audio_session", serde_json::json!("playback")),
        (
            "permissions",
            serde_json::json!({"android.permission.CAMERA": "Scan"}),
        ),
    ] {
        let finding = dev(key, value).to_string();
        assert!(finding.contains("simulator matches `missing`"), "{finding}");
    }

    // A Mac links the whole app from this checkout and goes on to the Simulator.
    let whole = cfg!(target_os = "macos");
    let finding = dev("moduleConfig", serde_json::json!({"meter": {}}));
    let message = finding["message"].as_str().unwrap();
    if whole {
        assert!(message.contains("simulator matches `missing`"), "{message}");
    } else {
        assert_eq!(finding["actual"], "/moduleConfig", "{finding}");
        assert!(message.contains("`moduleConfig` requires"), "{message}");
        assert!(!message.contains("this provider"), "{message}");
    }

    // The check names what the prebuilt hosts lack, and does not refuse the app. It names a style
    // that only a standalone app presents in a warning of its own.
    let mut linked = base.clone();
    linked["link"] = serde_json::json!(["sqlite"]);
    let balanced = source.replace("\"Read\"", "\"Read\" text-wrap-style=\"balance\"");
    for (manifest, source, keys) in [
        (&linked, source, &["`sqlite`"][..]),
        (&base, source, &[]),
        (&base, &balanced, &[]),
    ] {
        fs::write(&file, manifest.to_string()).unwrap();
        fs::write(app.join("app.contract"), source).unwrap();
        let findings = |command: &mut Command| {
            let output = command.output().unwrap();
            let mut result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
            result["findings"].take()
        };
        let mut check = Command::new(exact_bin());
        let check = findings(check.current_dir(app).args(["check", "ios", "--json"]));
        let check = check.as_array().unwrap();
        assert!(
            check.iter().all(|f| f["severity"] == "warning"),
            "{check:?}"
        );
        let said = check
            .iter()
            .find(|f| f["fixes"].to_string().contains("links this app whole"));
        assert_eq!(said.is_some(), !keys.is_empty(), "{check:?}");
        let Some(said) = said else { continue };
        let dev = findings(dev_ios(app, "missing").arg("--once"));
        let message = dev[0]["message"].as_str().unwrap();
        if whole {
            assert!(message.contains("simulator matches `missing`"), "{message}");
        } else {
            assert_eq!(said["message"], message);
        }
        for key in keys {
            assert!(said["message"].as_str().unwrap().contains(key), "{said}");
        }
    }
}

#[test]
fn dev_ios_links_an_app_whole_only_from_a_checkout() {
    let dir = dev_ios_fixture();
    let app = dir.path();
    let source = "component App:\n  view:\n    text \"Tea\" text-wrap-style=\"balance\"\n";
    fs::write(app.join("app.contract"), source).unwrap();
    for installed in [false, true] {
        let mut dev = dev_ios(app, "missing");
        if installed {
            let file = serde_json::json!({
                "sha256": "a".repeat(64), "bytes": 1, "executable": true,
            });
            let manifest = serde_json::json!({
                "version": 2, "commit": "a".repeat(40), "target": exact_toolchain::TARGET,
                "component": "core", "files": {format!("bin/exact{}", std::env::consts::EXE_SUFFIX): file}, "parts": {},
            });
            fs::write(app.join("manifest.json"), manifest.to_string()).unwrap();
            dev.env("EXACT_TOOLCHAIN_ROOT", app);
        }
        let output = dev.arg("--once").output().unwrap();
        let result: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        let message = result["findings"][0]["message"].as_str().unwrap();
        let expected = if installed || !cfg!(target_os = "macos") {
            "balance"
        } else {
            "simulator matches `missing`"
        };
        assert!(message.contains(expected), "{message}");
    }
}

#[test]
fn dev_ios_builds_no_web_site() {
    let dir = dev_ios_fixture();
    let app = dir.path();
    let output = dev_ios(app, "probe")
        .args(["--port", "0"])
        .output()
        .unwrap();
    let stderr = String::from_utf8(output.stderr).unwrap();
    assert_eq!(output.status.code(), Some(3), "{stderr}");
    assert!(stderr.contains("(iOS): building for"), "{stderr}");
    assert!(
        !stderr.contains("serving") && !stderr.contains("(web)"),
        "{stderr}"
    );
    assert!(!app.join(".exact/dev-web").exists());
}

/// Stands in for `xcrun`. It repeats an override in the Swift that the build tool writes.
const REPEATED_OVERRIDE: &str = r#"#!/bin/sh
for argument; do
  case $argument in */Links.swift)
    echo 'extension SceneButton { override func accessibilityActivate() -> Bool { true } }' >> "$argument" ;;
  esac
done
exec /usr/bin/xcrun "$@"
"#;

/// The development app links the optional Swift and Rust of every feature, so a change can stop
/// its build while every finished app still builds.
#[test]
#[ignore = "builds the development app; the hourly row cli-dev-ios runs it"]
fn dev_ios_once_builds_hello_and_refuses_a_repeated_override() {
    use exact_apple_tool::simulator::{pin, simctl};
    use std::os::unix::fs::PermissionsExt;

    struct Phone(String);
    impl Drop for Phone {
        fn drop(&mut self) {
            let _ = simctl(&["delete", &self.0]);
        }
    }

    let runtimes = simctl(&["list", "runtimes", "available", "-j"]).unwrap();
    if !runtimes.contains("SimRuntime.iOS-") {
        eprintln!("this Mac has no iOS Simulator runtime");
        std::process::exit(77);
    }
    let dir = TempDir::new().unwrap();
    let hello = Path::new(env!("CARGO_MANIFEST_DIR")).join("../apps/hello");
    for file in ["app.contract", "app.json"] {
        fs::copy(hello.join(file), dir.path().join(file)).unwrap();
    }
    let xcrun = dir.path().join("xcrun");
    fs::write(&xcrun, REPEATED_OVERRIDE).unwrap();
    fs::set_permissions(&xcrun, fs::Permissions::from_mode(0o755)).unwrap();

    // `exact dev ios` does not offer a simulator whose name begins with `exact3-`.
    let name = format!("dev-ios-once-{}", std::process::id());
    let phone = Phone(simctl(&["create", &name, pin().device_type]).unwrap());
    let home = std::env::var_os("HOME").unwrap();
    let dev = || {
        let mut dev = Command::new(exact_bin());
        for (name, folder) in [("CARGO_HOME", ".cargo"), ("RUSTUP_HOME", ".rustup")] {
            let default = || Path::new(&home).join(folder).into();
            dev.env(name, std::env::var_os(name).unwrap_or_else(default));
        }
        dev.current_dir(dir.path())
            .env_remove("EXACT_TOOLCHAIN_ROOT")
            .args(["dev", "ios", "--once", "--sim", &phone.0, "--json"]);
        dev
    };
    let built = dev().output().unwrap();
    assert!(built.status.success(), "{built:?}");

    // The built app is kept below `HOME`. Another one makes this run build it again.
    let refused = dev()
        .env("HOME", dir.path().join("home"))
        .env("EXACT_APPLE_TOOLS", dir.path())
        .output()
        .unwrap();
    assert_eq!(refused.status.code(), Some(3), "{refused:?}");
    let said = String::from_utf8(refused.stdout).unwrap();
    assert!(
        said.contains("'accessibilityActivate()' has already been overridden"),
        "{said}"
    );
}
