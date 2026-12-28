use super::sidebar::{observer, Device};
use exact_apple_tool::{build, root, simulator::simctl, Result};

#[test]
#[ignore = "hides the library of a split with UIKit's button on an owned iPad simulator"]
fn uikits_button_and_the_app_hide_the_same_pane() -> Result<()> {
    let source = root().join("apple/tool/tests/navigation/panes/app.contract");
    let product = build::build_simulator_app("panes", &source)?;
    let out = build::product_directory("ui-tests").join("panes");
    let device = Device(simctl(&[
        "create",
        "exact3-panes",
        "iPad Pro 11-inch (M5)",
    ])?);
    simctl(&["bootstatus", &device.0, "-b"])?;
    observer::install(&device.0, &product.bundle)?;
    let log = observer::observe(
        &device.0,
        &out,
        include_str!("panes/Observe.swift"),
        "Test Case",
    )?;
    let passed = |line: &str| line.contains("testPanes") && line.contains("passed");
    assert!(log.lines().any(passed));
    Ok(())
}
