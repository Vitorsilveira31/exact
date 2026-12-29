#![cfg(target_os = "macos")]

//! Automated iOS Simulator regression tests for modal sheet and DialogHost animation
//! lifecycle, race safety, departing-layer retention, and retried modal Back guards.
//!
//! Compiles production `Navigation.swift`, `ModalPresent.swift`, `Dialogs.swift`, and extracted
//! production helpers from `Applier.swift` / `App.swift` into real `UIWindowScene` probe apps on
//! an ephemeral owned simulator (always deleted on exit) and verifies with paired W1 seeds:
//! 1. Unified `shouldAnimateTransition` gating (window, visibility, wholeOrInitial, synchronous
//!    `animatePush: false`).
//! 2. Rapid present-then-dismiss mid-presentation (`isBeingPresented == true`) on BOTH
//!    `ModalChain` and `DialogHost` (single and cascading) without zombie controllers or deadlock.
//! 3. Cancelled interactive modal dismissal (`isBeingDismissed == true` -> `cancel()`) while
//!    retired on `ModalChain` without leaving an untracked zombie modal on screen.
//! 4. Retried modal presentation (`presentWaitingModals`) applies `#if BACK_GUARDS` back actions
//!    and pop guards to the newly registered modal stack.
//! 5. Departing `DialogHost` sheet content retention under `#if !NAVIGATION && ALERTS` keeps
//!    child views and layers mounted during animated dismissal and cleans them up on completion,
//!    while excluding `.alert` and synchronous dismissals.
//! 6. `DialogHost.close` cancels `pendingShows`, toggle (`case 6:`) during `isBeingDismissed`
//!    reopens cleanly, and `requestClose` / `acknowledge` ignore `isBeingDismissed` during
//!    cascading animated dismissals.
//! 7. `DialogHost.close(id)` followed by `refresh()` retiring `id` during `isBeingPresented`
//!    still dismisses `id` cleanly (no permanent zombie) and `owner()` skips dismissing dialogs.
//! 8. `modalPresenter()` never walks onto modals waiting in `modals.retiring` (e.g. while a child
//!    VC dismisses) so replacement modals never present on top of a retiring modal.

#[path = "navigation/applier_helpers.rs"]
mod applier_helpers;
#[path = "alerts/sheet_return.rs"]
mod sheet_return;

use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, Instant};

use exact_apple_tool::simulator::Simulator;
use exact_apple_tool::Failure;

fn repo_root() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .unwrap()
        .parent()
        .unwrap()
        .to_path_buf()
}

const MODAL_RACES_HARNESS: &str = concat!(
    include_str!("navigation/ModalStack.swift"),
    include_str!("navigation/ModalRacesHarness.swift")
);
const DIALOG_RACES_HARNESS: &str = concat!(
    include_str!("alerts/DialogScene.swift"),
    "\n",
    include_str!("alerts/DialogRacesHarness.swift")
);
const CROSS_PRESENTER_HARNESS: &str = include_str!("navigation/CrossPresenterHarness.swift");

fn build_probe_app(
    dir: &Path,
    tag: &str,
    module_name: &str,
    defines: &[&str],
    files: &[&Path],
) -> exact_apple_tool::Result<exact_apple_tool::build::Product> {
    let bundle = dir.join(format!("{module_name}-{tag}.app"));
    fs::create_dir_all(&bundle).map_err(|e| e.to_string())?;
    let id = format!("org.exact.modal-dialog-anim.{tag}");
    let plist = format!(
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>{module_name}</string>
<key>CFBundleIdentifier</key><string>{id}</string>
<key>CFBundleName</key><string>{module_name}</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>CFBundleVersion</key><string>1</string>
<key>MinimumOSVersion</key><string>17.0</string><key>UIDeviceFamily</key><array><integer>1</integer><integer>2</integer></array>
<key>UILaunchScreen</key><dict/>
<key>UIApplicationSceneManifest</key><dict>
  <key>UIApplicationSupportsMultipleScenes</key><false/>
  <key>UISceneConfigurations</key><dict>
    <key>UIWindowSceneSessionRoleApplication</key><array><dict>
      <key>UISceneConfigurationName</key><string>Exact</string>
      <key>UISceneClassName</key><string>UIWindowScene</string>
      <key>UISceneDelegateClassName</key><string>{module_name}.SceneDelegate</string>
    </dict></array>
  </dict>
</dict>
</dict></plist>"#
    );
    fs::write(bundle.join("Info.plist"), plist).map_err(|e| e.to_string())?;
    let executable = bundle.join(module_name);
    let sdk = exact_apple_tool::sdk_tool(
        "xcrun",
        &exact_apple_tool::strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]),
    )?;
    let triple = if cfg!(target_arch = "aarch64") {
        "arm64-apple-ios17.0-simulator"
    } else {
        "x86_64-apple-ios17.0-simulator"
    };
    let mut args = exact_apple_tool::strings(&[
        "swiftc",
        "-parse-as-library",
        "-sdk",
        &sdk,
        "-target",
        triple,
        "-swift-version",
        "5",
        "-module-name",
        module_name,
    ]);
    for d in defines {
        args.push("-D".into());
        args.push((*d).into());
    }
    args.push(
        repo_root()
            .join("apple/tool/tests/navigation/ModalRaceSupport.swift")
            .display()
            .to_string(),
    );
    for f in files {
        args.push(f.display().to_string());
    }
    args.extend(["-o".into(), executable.display().to_string()]);
    exact_apple_tool::run_swift(&args, dir)?;
    exact_apple_tool::run(
        "/usr/bin/codesign",
        &exact_apple_tool::strings(&["--force", "--sign", "-", &bundle.display().to_string()]),
    )?;
    Ok(exact_apple_tool::build::Product {
        bundle,
        executable,
        identifier: id,
        executable_bytes: 0,
        bundle_bytes: 0,
        ledger: Default::default(),
    })
}

struct TestSim(Option<TestSimInner>);

enum TestSimInner {
    Pinned(Simulator),
    Ephemeral(String),
}

impl Drop for TestSim {
    fn drop(&mut self) {
        if let Some(TestSimInner::Ephemeral(udid)) = self.0.take() {
            let _ = Command::new("xcrun")
                .args(["simctl", "shutdown", &udid])
                .output();
            let _ = Command::new("xcrun")
                .args(["simctl", "delete", &udid])
                .output();
        }
    }
}

impl TestSim {
    fn acquire(name: &str) -> exact_apple_tool::Result<Self> {
        match Simulator::named(name) {
            Ok(sim) => Ok(Self(Some(TestSimInner::Pinned(sim)))),
            Err(Failure::Environment(_)) => Self::create_ephemeral(name),
            Err(other) => Err(other),
        }
    }

    fn create_ephemeral(name: &str) -> exact_apple_tool::Result<Self> {
        let out = Command::new("xcrun")
            .args(["simctl", "list", "runtimes", "-j"])
            .output()
            .map_err(|e| format!("list runtimes: {e}"))?;
        let json: serde_json::Value =
            serde_json::from_slice(&out.stdout).map_err(|e| format!("parse runtimes: {e}"))?;
        let mut runtimes: Vec<&serde_json::Value> = json["runtimes"]
            .as_array()
            .ok_or("missing runtimes")?
            .iter()
            .filter(|r| {
                r["isAvailable"].as_bool() == Some(true)
                    && r["identifier"]
                        .as_str()
                        .is_some_and(|id| id.contains(".SimRuntime.iOS-"))
            })
            .collect();
        runtimes.sort_by(|a, b| {
            let id_a = a["identifier"].as_str().unwrap_or("");
            let id_b = b["identifier"].as_str().unwrap_or("");
            let base_a = id_a.matches('-').count();
            let base_b = id_b.matches('-').count();
            base_a.cmp(&base_b).then_with(|| id_b.cmp(id_a))
        });
        let runtime = runtimes
            .first()
            .ok_or("no available iOS simulator runtime")?;
        let runtime_id = runtime["identifier"].as_str().ok_or("missing runtime id")?;
        let device_type = runtime["supportedDeviceTypes"]
            .as_array()
            .and_then(|arr| {
                arr.iter()
                    .find(|d| {
                        d["identifier"]
                            .as_str()
                            .is_some_and(|id| id.contains("iPhone"))
                    })
                    .and_then(|d| d["identifier"].as_str())
            })
            .ok_or("no iPhone device type for runtime")?;
        let created = Command::new("xcrun")
            .args(["simctl", "create", name, device_type, runtime_id])
            .output()
            .map_err(|e| format!("simctl create: {e}"))?;
        if !created.status.success() {
            return Err(format!(
                "simctl create failed: {}",
                String::from_utf8_lossy(&created.stderr)
            )
            .into());
        }
        let udid = String::from_utf8_lossy(&created.stdout).trim().to_owned();
        let sim = Self(Some(TestSimInner::Ephemeral(udid.clone())));
        let _ = Command::new("xcrun")
            .args(["simctl", "boot", &udid])
            .status();
        let status = Command::new("xcrun")
            .args(["simctl", "bootstatus", &udid, "-b"])
            .status()
            .map_err(|e| format!("bootstatus: {e}"))?;
        if !status.success() {
            return Err("ephemeral simulator failed to boot".into());
        }
        Ok(sim)
    }

    fn run_probe_with_stderr(
        udid: &str,
        docs: &Path,
        product: &exact_apple_tool::build::Product,
        record: &str,
        args: &[&str],
    ) -> exact_apple_tool::Result<(Vec<String>, String)> {
        let report_path = docs.join(record);
        let _ = fs::remove_file(&report_path);
        let stderr_path = docs.join(format!("{record}.stderr"));
        let _ = fs::remove_file(&stderr_path);
        let mut launch = Command::new("xcrun");
        launch.args([
            "simctl",
            "launch",
            &format!("--stderr={}", stderr_path.display()),
            udid,
            &product.identifier,
        ]);
        launch.args(args);
        let launched = launch.output().map_err(|e| format!("simctl launch: {e}"))?;
        if !launched.status.success() {
            return Err(format!(
                "simctl launch failed: {}",
                String::from_utf8_lossy(&launched.stderr)
            )
            .into());
        }
        let deadline = Instant::now() + Duration::from_secs(30);
        let content = loop {
            if let Ok(bytes) = fs::read(&report_path) {
                if let Ok(val) = serde_json::from_slice::<serde_json::Value>(&bytes) {
                    break Ok(val);
                }
            }
            if Instant::now() >= deadline {
                let log = fs::read_to_string(&stderr_path).unwrap_or_default();
                break Err(exact_apple_tool::Failure::Internal(format!(
                    "timed out waiting for {record} in {} (stderr: {log})",
                    docs.display()
                )));
            }
            std::thread::sleep(Duration::from_millis(50));
        };
        let _ = Command::new("xcrun")
            .args(["simctl", "terminate", udid, &product.identifier])
            .output();
        let stderr_log = fs::read_to_string(&stderr_path).unwrap_or_default();
        let failures = content?["failures"]
            .as_array()
            .ok_or("missing failures array")?
            .iter()
            .map(|v| v.as_str().unwrap_or_default().to_owned())
            .collect();
        Ok((failures, stderr_log))
    }

    fn run_probe(
        &mut self,
        product: &exact_apple_tool::build::Product,
        record: &str,
        args: &[&str],
    ) -> exact_apple_tool::Result<(Vec<String>, String)> {
        match self.0.as_mut().expect("simulator active") {
            TestSimInner::Pinned(device) => {
                device.install(product)?;
                let docs = device.documents(product)?;
                Self::run_probe_with_stderr(&device.id, &docs, product, record, args)
            }
            TestSimInner::Ephemeral(udid) => {
                let inst = Command::new("xcrun")
                    .args([
                        "simctl",
                        "install",
                        udid,
                        &product.bundle.display().to_string(),
                    ])
                    .output()
                    .map_err(|e| format!("simctl install: {e}"))?;
                if !inst.status.success() {
                    return Err(format!(
                        "simctl install failed: {}",
                        String::from_utf8_lossy(&inst.stderr)
                    )
                    .into());
                }
                let data_out = Command::new("xcrun")
                    .args([
                        "simctl",
                        "get_app_container",
                        udid,
                        &product.identifier,
                        "data",
                    ])
                    .output()
                    .map_err(|e| format!("get_app_container: {e}"))?;
                let docs = PathBuf::from(String::from_utf8_lossy(&data_out.stdout).trim())
                    .join("Documents");
                Self::run_probe_with_stderr(udid, &docs, product, record, args)
            }
        }
    }

    fn delete(mut self) -> exact_apple_tool::Result<()> {
        match self.0.take() {
            Some(TestSimInner::Pinned(mut device)) => device.delete(),
            Some(TestSimInner::Ephemeral(udid)) => {
                let _ = Command::new("xcrun")
                    .args(["simctl", "shutdown", &udid])
                    .output();
                let out = Command::new("xcrun")
                    .args(["simctl", "delete", &udid])
                    .output()
                    .map_err(|e| format!("simctl delete: {e}"))?;
                if !out.status.success() {
                    return Err(format!(
                        "simctl delete failed: {}",
                        String::from_utf8_lossy(&out.stderr)
                    )
                    .into());
                }
                Ok(())
            }
            None => Ok(()),
        }
    }
}

fn run_probe(
    device: &mut TestSim,
    product: &exact_apple_tool::build::Product,
    record: &str,
    args: &[&str],
) -> exact_apple_tool::Result<(Vec<String>, String)> {
    device.run_probe(product, record, args)
}

include!("navigation/modal_races.rs");

#[test]
#[ignore = "shows native controller views in a simulator window"]
fn child_controllers_wait_for_dialog_placement() -> exact_apple_tool::Result<()> {
    let tmp = tempfile::tempdir()?;
    let root = repo_root();
    let swift = root.join("apple/swift");
    let native = root.join("apple/native-views");
    let helpers = tmp.path().join("Helpers.swift");
    fs::write(
        &helpers,
        applier_helpers::extract_applier_animation_helpers(include_str!(
            "../../swift/Applier.swift"
        )),
    )?;
    let app = build_probe_app(
        tmp.path(),
        "dialog-children",
        "DialogChildren",
        &["ALERTS", "DIALOG_COMMANDS"],
        &[
            &helpers,
            &swift.join("Dialogs.swift"),
            &swift.join("DialogPresentation.swift"),
            &swift.join("AlertUpdate.swift"),
            &root.join("modules/apple-runtime/ExactAppModules.swift"),
            &native.join("NativeProviders.swift"),
            &native.join("NativeMount.swift"),
            &native.join("NativeViewHost.swift"),
            &native.join("PresentationOwner.swift"),
            &native.join("DialogPresenter.swift"),
            &root.join("apple/tool/tests/alerts/DialogScene.swift"),
            &root.join("apple/tool/tests/alerts/DialogChildren.swift"),
        ],
    )?;
    let mut device = TestSim::acquire("dialog-children")?;
    let (failures, log) = run_probe(&mut device, &app, "dialog-children.json", &[])?;
    device.delete()?;
    assert!(failures.is_empty(), "{failures:?}\n{log}");
    Ok(())
}
