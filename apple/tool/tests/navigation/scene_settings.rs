#[path = "../navigation_forms/observer.rs"]
mod observer;

use exact_apple_tool::{
    build::{self, Options},
    root,
    simulator::Simulator,
    Result,
};

#[test]
#[ignore = "opens two scenes of one app on an owned iPad simulator"]
fn a_setting_saved_in_one_scene_reaches_the_other() -> Result<()> {
    let source = root().join("apple/tool/tests/navigation/scene_settings/app.contract");
    let options = Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let product = build::build_app_core_from(options, "scene-settings", &source)?;
    let mut device = Simulator::pad(&format!("scene-settings-{}", std::process::id()))?;
    observer::install(&device.id, &product.bundle)?;
    let out = build::product_directory("ui-tests").join("scene-settings");
    let swift =
        include_str!("scene_settings/Observe.swift").replace("BUNDLE_ID", &product.identifier);
    let log = observer::observe(&device.id, &out, &swift, "Test Case")?;
    let passed = |line: &str| line.contains("testScenes") && line.contains("passed");
    assert!(log.lines().any(passed), "{log}");
    device.delete()
}
