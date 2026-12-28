//! Arranged panes, the guide of a bar and system margins on a simulated folding phone
//! (LLP 1245.000, LLP 1263.000).
#![cfg(target_os = "macos")]

#[path = "navigation_forms/observer.rs"]
mod observer;
#[path = "support/own_simulator.rs"]
mod own_simulator;

use exact_apple_tool::{build, root, Result};
use std::fs;

#[test]
#[ignore = "folds an owned iPhone Duo simulator"]
fn panes_bar_and_margins_follow_the_fold() -> Result<()> {
    let tests = root().join("apple/tool/tests/duo_panes");
    let product = build::build_simulator_app("duo-panes", &tests.join("app/app.contract"))?;
    let out = build::product_directory("ui-tests").join("duo-panes");
    let phone = own_simulator::acquire_duo_or_ios_simulator().ok_or("no iOS runtime")?;
    observer::install(&phone.udid, &product.bundle)?;
    let source = fs::read_to_string(tests.join("Fold.swift")).map_err(|e| e.to_string())?;
    let source = source.replace("BUNDLE_ID", &product.identifier);
    let log = observer::observe(&phone.udid, &out, &source, "DUO")?;
    for name in [
        "testShortcuts",
        "testDialogShortcut",
        "testFixedPad",
        "testFoldedPad",
        "testPanes",
        "testLooks",
        "testStripOverPlayer",
        "testOverlayEdges",
        "testFit",
        "testStrip",
        "testMargins",
    ] {
        let passed = |line: &str| line.contains(&format!(" {name}]")) && line.contains("passed");
        assert!(log.lines().any(passed), "{name}");
    }
    Ok(())
}

#[test]
#[ignore = "turns a page on an owned iPhone Duo simulator"]
fn hinge_moves_the_page_within_one_posture() -> Result<()> {
    let app = root().join("modules/packages/sensors/tests/page/app.contract");
    let product = build::build_simulator_app("hinge", &app)?;
    let out = build::product_directory("ui-tests").join("hinge");
    let phone = own_simulator::acquire_duo_or_ios_simulator().ok_or("no iOS runtime")?;
    observer::install(&phone.udid, &product.bundle)?;
    let source = fs::read_to_string(root().join("apple/tool/tests/duo_panes/Hinge.swift"))
        .map_err(|e| e.to_string())?
        .replace("BUNDLE_ID", &product.identifier);
    let log = observer::observe(&phone.udid, &out, &source, "HINGE")?;
    assert!(log
        .lines()
        .any(|line| line.contains(" testAngle]") && line.contains("passed")));
    Ok(())
}

#[test]
#[ignore = "launches on the outer display of an owned iPhone Duo simulator"]
fn unavailable_scene_leaves_the_route_in_place() -> Result<()> {
    let dir = tempfile::tempdir()?;
    let app = dir.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"org.example.cards","name":"Cards"},"packages":["local/scenes"]}"#,
    )?;
    for (path, contents) in exact_module_schema::local::install::files("scenes")? {
        let file = app.join("modules/scenes").join(path);
        fs::create_dir_all(file.parent().unwrap())?;
        fs::write(file, contents)?;
    }
    let source = app.join("app.contract");
    let cards =
        fs::read_to_string(root().join("modules/schema/src/local/install/scenes/cards.contract"))?;
    // A press can already be on its way when the display changes.
    fs::write(
        &source,
        cards.replace("text \"Deck\"", "button \"Ask anyway\" press=compare"),
    )?;
    let product = build::build_simulator_app("scene-cards", &source)?;
    let out = build::product_directory("ui-tests").join("scene-cards");
    let phone = own_simulator::acquire_duo_or_ios_simulator().ok_or("no iOS runtime")?;
    observer::install(&phone.udid, &product.bundle)?;
    let source = fs::read_to_string(root().join("apple/tool/tests/duo_panes/Scenes.swift"))?;
    let log = observer::observe(
        &phone.udid,
        &out,
        &source.replace("BUNDLE_ID", &product.identifier),
        "DUO",
    )?;
    assert!(log
        .lines()
        .any(|line| line.contains(" testScenes]") && line.contains("passed")));
    Ok(())
}

#[test]
#[ignore = "checks the current display of an iPhone Duo simulator"]
fn bar_axis_on_duo() -> Result<()> {
    let tests = root().join("apple/tool/tests/duo_panes");
    let product = build::build_simulator_app("bar-axis", &tests.join("axis/app.contract"))?;
    let out = build::product_directory("ui-tests").join("bar-axis");
    let mut phone = exact_apple_tool::simulator::Simulator::duo("k-duo-bar-axis")?;
    observer::install(&phone.id, &product.bundle)?;
    let source = fs::read_to_string(tests.join("Axis.swift")).map_err(|e| e.to_string())?;
    let source = source.replace("BUNDLE_ID", &product.identifier);
    let log = observer::observe(&phone.id, &out, &source, "AXIS")?;
    phone.delete()?;
    assert!(log
        .lines()
        .any(|line| line.contains(" testAxis]") && line.contains("passed")));
    Ok(())
}
