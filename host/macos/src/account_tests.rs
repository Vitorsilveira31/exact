use std::fs;

#[test]
fn seeded_macos_account_selects_one_archive_and_its_own_startup() {
    use super::{compile_presented_app, emit_links, host_sources, root, MacosAppConfig};
    let work = tempfile::tempdir().unwrap();
    let mut account = None;
    for name in ["notes/release", "hello", "notes", "notes/fixtures/local"] {
        let dir = root().join("apps").join(name);
        let app = compile_presented_app(&dir, None, false).unwrap();
        let expected = name == "notes/release";
        for release in [false, true] {
            let mut config = MacosAppConfig::load(&dir).unwrap();
            let mut selected = app.select(&mut config, release);
            let local = name == "notes/fixtures/local";
            assert_eq!(selected.origin, local || expected, "{name}");
            assert_eq!(selected.archive_plan.piece == "origin", local, "{name}");
            if selected.origin {
                assert!(!selected.no_std && !selected.tier2 && !selected.custom_fonts);
                assert!(!selected.archive_plan.ibex_carrier && !selected.archive_plan.tier2);
            }
            if expected {
                assert_eq!(config.url_schemes, ["com.exact.notebookauth"]);
                assert!(!selected.transport && !selected.worker_engine && !selected.multi_window);
                account = selected.account.clone();
            }
            let matches = |s: &super::SelectedPlan| {
                let (header, swift) = emit_links(s);
                let paths = host_sources(s, work.path(), false);
                let has = |file: &str| paths.iter().any(|p| p.ends_with(file));
                [
                    s.archive_plan.piece == "account-origin",
                    has("AccountStartup.swift"),
                    has("AccountOriginHost.swift"),
                    has("AuthHost.swift"),
                    header.contains("exact_account_origin_begin"),
                    swift.contains("MacAccountStartup.begin"),
                    swift.contains(super::ACCOUNT_SIGNING_REMEDY),
                    swift.contains("let queryAppScrollQuiet = exact_account_view_scroll_quiet"),
                    swift.contains("closeAuthHost(host)"),
                    swift.contains("com.exact.notebookauth:/oauth"),
                ]
                .into_iter()
                .all(|found| found == expected)
                    && (!expected
                        || (!has("OriginStartup.swift")
                            && !swift.contains("exact_origin_view_")
                            && !swift.contains("MacTransportHost")))
            };
            assert!(matches(&selected), "{name}, release={release}");
            // Drop the hooks from the account build or leak them into another product.
            selected.account = if expected { None } else { account.clone() };
            assert!(!matches(&selected), "{name}");
        }
    }
}

#[test]
fn seeded_macos_capture_entitlements_remain_independent_of_apple_sign_in() {
    let mut packages = super::local::Packages::default();
    for camera in [false, true] {
        for microphone in [false, true] {
            packages.purposes.clear();
            let mut keys = String::new();
            if camera {
                packages
                    .purposes
                    .insert("NSCameraUsageDescription".into(), "Scan".into());
                keys.push_str("<key>com.apple.security.device.camera</key><true/>");
            }
            if microphone {
                packages
                    .purposes
                    .insert("NSMicrophoneUsageDescription".into(), "Record".into());
                keys.push_str("<key>com.apple.security.device.audio-input</key><true/>");
            }
            packages.apple_sign_in = false;
            assert_eq!(
                crate::plist::module_entitlements(&packages),
                format!(
                    r#"<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict>{keys}</dict></plist>"#
                )
            );
            packages.apple_sign_in = true;
            let xml = crate::plist::module_entitlements(&packages);
            assert!(xml.contains(&keys));
            assert_eq!(xml.matches("com.apple.developer.applesignin").count(), 1);
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_apple_sign_in_requires_external_signing_before_staging() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module = root.join("modules/probe");
    fs::create_dir_all(module.join("macos")).unwrap();
    fs::write(module.join("macos/Probe.swift"), "").unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires signin.apple\n  async read() -> string\n",
    )
    .unwrap();
    let manifest = root.join("app.json");
    let approved = r#"{"app":{"id":"test.probe","name":"Probe"},"packages":["local/probe"],"grants":["signin.apple"]}"#;
    fs::write(&manifest, approved).unwrap();
    let entry = root.join("app.contract");
    fs::write(&entry, "component App:\n  view:\n    text \"Hello\"\n").unwrap();

    // A file in place of the output directory stops admitted builds before Xcode.
    let build = |release, unsigned, signing_identity| {
        super::build_app(
            root,
            &super::MacosBuildOptions {
                release,
                unsigned,
                signing_identity,
                out_dir: Some(entry.clone()),
                ..Default::default()
            },
        )
        .unwrap_err()
    };
    let staging = build(false, false, None);
    assert!(staging.contains("app.contract/work"), "{staging}");
    let mut unused: serde_json::Value = serde_json::from_str(approved).unwrap();
    unused["host"]["macos"]["resources"] = serde_json::json!([
        {"from":"missing.txt", "to":"Resources/hello.txt"}
    ]);
    fs::write(&manifest, unused.to_string()).unwrap();
    let plan = || {
        let mut result = serde_json::json!({});
        let mut blockers = Vec::new();
        let options = super::MacosBuildOptions {
            unsigned: true,
            ..Default::default()
        };
        super::record_signing_plan(&mut result, root, &options, &mut blockers).unwrap();
        assert!(blockers.is_empty());
        result
    };
    assert!(plan().get("entitlements").is_none());
    fs::write(
        &entry,
        r#"use read from "local/probe"
component App:
  mutation answer as shape string
  action start:
    send answer = read()
  view:
    button "Read" press=start
"#,
    )
    .unwrap();
    fs::write(&manifest, approved.replace("\"signin.apple\"", "")).unwrap();
    let missing = build(false, false, None);
    assert!(
        missing.contains("[manifest-grant-missing]") && missing.contains("signin.apple"),
        "{missing}"
    );

    fs::write(&manifest, approved).unwrap();
    let result = plan();
    let xml = result["entitlements"].as_str().unwrap();
    assert!(xml.contains(
        "<key>com.apple.developer.applesignin</key><array><string>Default</string></array>"
    ));
    assert_eq!(xml.matches("<key>").count(), 1);
    for release in [false, true] {
        assert_eq!(build(release, true, None), staging);
    }
    for why in [
        build(false, false, None),
        build(true, false, None),
        build(true, false, Some("Example".into())),
        super::build_or_stamp_dev_host(root, &entry).unwrap_err(),
    ] {
        for detail in [
            "--unsigned",
            "provisioning profile",
            "Mac development",
            "Mac App Store",
            "Developer ID",
            r#"com.apple.developer.applesignin = ["Default"]"#,
        ] {
            assert!(why.contains(detail), "{why}");
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_refuses_identity_only_signing_before_staging() {
    let output = tempfile::NamedTempFile::new().unwrap();
    let options = super::MacosBuildOptions {
        release: true,
        signing_identity: Some("test".into()),
        out_dir: Some(output.path().into()),
        ..Default::default()
    };
    let dir = super::root().join("apps/notes/release");
    let why = super::build_app(&dir, &options).unwrap_err();
    assert!(
        why.contains("Sign-in unavailable") && why.contains("provisioning profile"),
        "{why}"
    );
    assert!(why.contains("--unsigned"), "{why}");
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_requires_a_private_keychain_group() {
    let dir = tempfile::tempdir().unwrap();
    let main = dir.path().join("main.swift");
    fs::write(
        &main,
        r#"
import Foundation
import Security

// Give the ad hoc probe a valid private group. Only its code signature should refuse it.
func SecTaskCopyValuesForEntitlements(
  _ task: SecTask, _ names: CFArray, _ error: UnsafeMutablePointer<Unmanaged<CFError>?>?
) -> CFDictionary? {
  ["com.apple.application-identifier": app] as CFDictionary
}
let id = "com.exact.notes"
let app = "PREFIX." + id
let allows = MacAccountSigning.privateGroup
precondition(!MacAccountSigning.allows(id))
precondition(allows(id, app, nil))
precondition(allows(id, app, [app]))
precondition(!allows(id, nil, nil))
precondition(!allows(id, "PREFIX.other." + id, nil))
precondition(!allows(id, app, ["PREFIX.shared", app]))
precondition(!allows(id, app, ["PREFIX.shared"]))
precondition(!allows(id, app, app))
"#,
    )
    .unwrap();
    let probe = dir.path().join("probe");
    let compiled = std::process::Command::new("xcrun")
        .args(["swiftc", "../../apple/auth/swift/AccountSigning.swift"])
        .arg(main)
        .arg("-o")
        .arg(&probe)
        .status()
        .unwrap();
    assert!(compiled.success());
    assert!(std::process::Command::new(probe)
        .status()
        .unwrap()
        .success());
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_retires_the_view_before_another_login() {
    use std::process::Command;
    let dir = tempfile::tempdir().unwrap();
    let plist = dir.path().join("Info.plist");
    fs::write(
        &plist,
        "<plist><dict><key>CFBundleIdentifier</key><string>com.exact.notes</string></dict></plist>",
    )
    .unwrap();
    let probe = dir.path().join("mount");
    assert!(Command::new("xcrun")
        .args([
            "swiftc",
            "../../apple/account-origin/swift/AccountStartup.swift",
            "tests/AccountMount.swift",
            "-Xlinker",
            "-sectcreate",
            "-Xlinker",
            "__TEXT",
            "-Xlinker",
            "__info_plist",
            "-Xlinker",
        ])
        .arg(plist)
        .arg("-o")
        .arg(&probe)
        .status()
        .unwrap()
        .success());
    let run = |mode: &str| Command::new(&probe).arg(mode).status().unwrap().code();
    assert_eq!(run("unsigned"), Some(0));
    assert_eq!(run("swap"), Some(0));
    assert_eq!(run("keep-old-view"), Some(2));
}
