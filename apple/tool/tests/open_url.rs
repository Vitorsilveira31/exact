#![cfg(target_os = "macos")]

use exact_apple_tool::build::{self, Options};
use std::{fs, process::Command};

#[test]
fn open_url_release_links_only_for_url_opens() {
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("app.contract");
    fs::write(
        &source,
        "component App:\n  action settings:\n    openURL(\"app-settings:\")\n  view:\n    button press=settings:\n      text \"Settings\"\n",
    )
    .unwrap();
    for (name, entry, engine, selected) in [
        (
            "open-url-plain",
            exact_apple_tool::root().join("apps/hello/app.contract"),
            "",
            false,
        ),
        ("open-url-settings", source, "", true),
        (
            "open-url-companion",
            exact_apple_tool::root().join("apple/tool/tests/companion/app.contract"),
            "-core",
            true,
        ),
    ] {
        build::compile_app_from(
            Options {
                simulator: false,
                development: false,
                reference: false,
            },
            name,
            &entry,
        )
        .unwrap();
        let obj = build::product_directory("compile-only")
            .join(format!("device-{name}{engine}-release/ExactHello.o"));
        let nm = Command::new("xcrun").arg("nm").arg(&obj).output().unwrap();
        assert!(nm.status.success());
        let symbols = String::from_utf8(nm.stdout).unwrap();
        assert_eq!(
            symbols.contains("canOpenURL:"),
            name == "open-url-companion",
            "{name}"
        );
        assert_eq!(
            symbols.contains("UIApplicationOpenSettingsURLString"),
            selected,
            "{name}"
        );
    }
}

#[test]
fn open_url_opens_only_allowed_schemes_from_complete_commands() {
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("main.swift");
    let opener =
        fs::read_to_string(exact_apple_tool::root().join("apple/swift/OpenURL.swift")).unwrap();
    fs::write(
        &source,
        opener.replace("import UIKit", include_str!("OpenURLHarness.swift"))
            + &include_str!("../../url-result/URLResult.swift").replace("import UIKit", ""),
    )
    .unwrap();
    let binary = dir.path().join("open-url-test");
    assert!(Command::new("xcrun")
        .arg("swiftc")
        .arg(&source)
        .arg("-o")
        .arg(&binary)
        .status()
        .unwrap()
        .success());
    assert!(Command::new(&binary).status().unwrap().success());
}
