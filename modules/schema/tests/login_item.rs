#![cfg(target_os = "macos")]

use std::{fs, process::Command};

#[test]
fn login_item_reports_the_service_status_and_follows_activation() {
    assert_eq!(probe(false), 0);
}

#[test]
fn seeded_enabled_from_the_request_fails_pending_approval() {
    assert_eq!(probe(true), 42);
}

fn probe(seed: bool) -> i32 {
    let dir = tempfile::tempdir().unwrap();
    let provider = dir.path().join("LoginItem.swift");
    let binary = dir.path().join("probe");
    let source = include_str!("../../packages/login-item/swift/LoginItem.swift")
        .replace("import ExactAppModules", "")
        .replace("import ExactModules", "");
    let source = if seed {
        source.replace("let value = snapshot()", "let value = LoginItem(enabled: args.enabled, status: snapshot().status, launchedAtLogin: launchedAtLogin)")
    } else {
        source
    };
    fs::write(&provider, source).unwrap();
    assert!(Command::new("swiftc")
        .args(["-swift-version", "6"])
        .arg(provider)
        .arg("../packages/login-item/tests/Probe.swift")
        .arg("-o")
        .arg(&binary)
        .status()
        .unwrap()
        .success());
    Command::new(binary).status().unwrap().code().unwrap()
}
