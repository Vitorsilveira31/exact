use super::{fs, output, stage};
use exact_apple_tool::{
    build::{self, resident::Resident},
    simulator::Simulator,
    Result,
};
use std::path::Path;

#[path = "../navigation_forms/observer.rs"]
pub(super) mod observer;

fn app(out: &Path, name: &str, source: &str) -> Result<std::path::PathBuf> {
    let staged = stage(out, name, serde_json::json!({}))?;
    fs::write(staged.join("app.contract"), source).map_err(|error| error.to_string())?;
    let manifest = format!(r#"{{"app": {{"id": "org.exact.{name}", "name": "Canvas Keys"}}}}"#);
    fs::write(staged.join("app.json"), manifest).map_err(|error| error.to_string())?;
    Ok(staged)
}

#[test]
#[ignore = "types on a focused canvas and box with both keyboards of a simulator"]
fn a_focused_canvas_or_box_hears_each_key() -> Result<()> {
    let out = output();
    let keys = app(&out, "canvas-keys", include_str!("keys.contract"))?;
    let bare = app(&out, "canvas-keyboard", include_str!("keyboard.contract"))?;
    let release = build::build_simulator_app("canvas-keys", &keys.join("app.contract"))?;
    let page = build::build_simulator_app("canvas-keyboard", &bare.join("app.contract"))?;
    let resident = Resident::launch("canvas-keys", &out.join("resident"), &keys)?;
    let all = &[
        "testHardwareKeys",
        "testSoftwareKeys",
        "testFieldBesideCanvas",
        "testFocusCommands",
    ][..];
    let fieldless = &[
        "testPageEndsAboveKeyboard",
        "testClosedSectionGivesUpKeyboard",
    ][..];
    let runs = [
        (&release.identifier, &release.bundle, all),
        (&page.identifier, &page.bundle, fieldless),
        (
            &resident.identifier,
            &resident.bundle,
            &["testSoftwareKeys"],
        ),
    ];
    let mut device = Simulator::named(&format!("canvas-keys-{}", std::process::id()))?;
    let mut failures = Vec::new();
    for (index, (identifier, bundle, tests)) in runs.into_iter().enumerate() {
        let mut swift = include_str!("Keys.swift").replace("org.exact.canvas-keys", identifier);
        for name in [all, fieldless].concat() {
            if !tests.contains(&name) {
                swift = swift.replace(&format!("func {name}()"), &format!("func skip{name}()"));
            }
        }
        let run = out.join(format!("observe-{index}"));
        fs::create_dir_all(&run).map_err(|error| error.to_string())?;
        let log = observer::install(&device.id, bundle)
            .and_then(|()| observer::observe(&device.id, &run, &swift, "Test Case"));
        match log {
            Ok(log) => {
                for name in tests {
                    let passed = |line: &str| line.contains(name) && line.contains("passed");
                    if !log.lines().any(passed) {
                        failures.push(format!("{identifier} did not run {name}"));
                    }
                }
            }
            Err(error) => failures.push(format!("{identifier}: {error}")),
        }
    }
    device.delete()?;
    assert!(failures.is_empty(), "{}", failures.join("\n"));
    Ok(())
}
