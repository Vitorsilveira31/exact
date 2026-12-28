//! The menu of the app's icon on a simulated Home Screen (LLP 1133.023 D1, D2).
#![cfg(target_os = "macos")]

#[path = "navigation_forms/observer.rs"]
mod observer;

use exact_apple_tool::{
    build, root,
    simulator::{pin, simctl},
    Result,
};
use std::fs;

struct Phone(String);

impl Drop for Phone {
    fn drop(&mut self) {
        let _ = simctl(&["shutdown", &self.0]);
        let _ = simctl(&["delete", &self.0]);
    }
}

#[test]
#[ignore = "presses the app's icon on an owned iOS simulator"]
fn rows_in_the_menu_of_the_app_icon_act_warm_and_cold() -> Result<()> {
    exercise("quick-actions", "", &["testWarm", "testCold"])
}

#[test]
#[ignore = "presses rows from a saved collection on an owned iOS simulator"]
fn icon_rows_follow_collection_edits() -> Result<()> {
    exercise("quick-notes", "notes", &["testEdits"])
}

fn exercise(app: &str, folder: &str, cases: &[&str]) -> Result<()> {
    let tests = root().join("apple/tool/tests/quick_actions").join(folder);
    let options = build::Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let product = build::build_path(options, app, &tests.join("app.contract"), true)?;
    let out = build::product_directory("ui-tests").join(app);
    let pin = pin();
    let phone = &[
        "create",
        &format!("exact3-{app}"),
        pin.device_type,
        pin.runtime,
    ];
    let phone = Phone(simctl(phone)?);
    simctl(&["bootstatus", &phone.0, "-b"])?;
    observer::install(&phone.0, &product.bundle)?;
    let source = fs::read_to_string(tests.join("Home.swift")).map_err(|e| e.to_string())?;
    let source = source.replace("BUNDLE_ID", &product.identifier);
    let log = observer::observe(&phone.0, &out, &source, "Test Case")?;
    for &name in cases {
        assert!(
            log.lines()
                .any(|line| line.contains(name) && line.contains("passed")),
            "{name}"
        );
    }
    Ok(())
}
