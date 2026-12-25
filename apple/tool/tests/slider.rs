#![cfg(target_os = "macos")]

use exact_apple_tool::build::{build_app_core_from, Options};
use std::{fs, path::Path, process::Command};

#[test]
#[ignore = "links two release apps with the iOS Simulator SDK"]
fn only_the_range_product_links_a_slider() {
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("app.contract");
    fs::write(
        dir.path().join("app.json"),
        r#"{"app":{"id":"org.exact.level","name":"Level"}}"#,
    )
    .unwrap();
    for (name, control, selected) in [
        (
            "slider-range",
            r#"input type="range" min=2 max=9 step=2 bind=level aria-label="Level""#,
            true,
        ),
        (
            "slider-select",
            "select aria-label=\"Level\":\n      option \"Two\" value=\"2\"",
            false,
        ),
    ] {
        fs::write(
            &source,
            format!("component App:\n  state level = 4\n  view:\n    {control}\n"),
        )
        .unwrap();
        let product = build_app_core_from(
            Options {
                simulator: true,
                development: false,
                reference: false,
            },
            name,
            &source,
        )
        .unwrap();
        let symbols =
            fs::read_to_string(product.bundle.parent().unwrap().join("symbols.txt")).unwrap();
        for token in ["SceneSlider", "UISlider"] {
            assert_eq!(
                symbols.contains(token),
                selected,
                "{name} linked {token} unexpectedly or omitted it"
            );
        }
        assert_eq!(symbols.contains("SceneSelect"), !selected);
    }
}

/// Runs a Swift probe with each version of one host file and expects its exit status.
fn run_probe(host: &str, probe: &str, versions: &[(String, i32)]) {
    let dir = tempfile::tempdir().unwrap();
    let path = dir.path();
    let here = Path::new(env!("CARGO_MANIFEST_DIR"));
    fs::write(path.join("Scene.h"), exact_scene::NATIVE_C_HEADER).unwrap();
    fs::write(path.join("Scene.swift"), exact_scene::NATIVE_SWIFT).unwrap();
    let borrowed = std::env::var("EXACT_TEST_BOOTED_SIMULATOR").ok();
    let sim = borrowed
        .is_none()
        .then(|| exact_apple_tool::simulator::Simulator::create().unwrap());
    let id = borrowed
        .as_deref()
        .unwrap_or_else(|| &sim.as_ref().unwrap().id);
    for (swift, expected) in versions {
        fs::write(path.join(host), swift).unwrap();
        let binary = path.join("probe");
        let compile = Command::new("xcrun")
            .args([
                "--sdk",
                "iphonesimulator",
                "swiftc",
                "-parse-as-library",
                "-target",
                "arm64-apple-ios16.0-simulator",
                "-import-objc-header",
            ])
            .arg(path.join("Scene.h"))
            .arg(path.join("Scene.swift"))
            .arg(path.join(host))
            .arg(here.join("tests/slider").join(probe))
            .arg("-o")
            .arg(&binary)
            .output()
            .unwrap();
        assert!(
            compile.status.success(),
            "{}",
            String::from_utf8_lossy(&compile.stderr)
        );
        let result = Command::new("xcrun")
            .args(["simctl", "spawn", id])
            .arg(binary)
            .output()
            .unwrap();
        assert_eq!(
            result.status.code(),
            Some(*expected),
            "{}{}",
            String::from_utf8_lossy(&result.stdout),
            String::from_utf8_lossy(&result.stderr)
        );
    }
}

fn host_source(name: &str) -> String {
    fs::read_to_string(
        Path::new(env!("CARGO_MANIFEST_DIR"))
            .join("../swift")
            .join(name),
    )
    .unwrap()
}

/// The source with one fault, and the status the probe must report for it.
fn seed(source: &str, from: &str, to: &str, status: i32) -> (String, i32) {
    assert!(source.contains(from), "{from}");
    (source.replace(from, to), status)
}

#[test]
#[ignore = "runs the production UISlider on an iOS Simulator"]
fn slider_delivers_snapped_input_then_one_change() {
    let source = host_source("Slider.swift");
    let versions = [
        (source.clone(), 0),
        seed(&source, "send(.controlchange)", "send(.controlinput)", 42),
        seed(&source, "slider.fill(form)", "", 43),
    ];
    run_probe("Slider.swift", "Probe.swift", &versions);
}

#[test]
#[ignore = "runs the production UIStepper on an iOS Simulator"]
fn stepper_keeps_a_held_step_and_stops_at_the_last() {
    let source = host_source("Stepper.swift");
    let versions = [
        (source.clone(), 0),
        seed(&source, "guard unanswered == 0 else { return }", "", 42),
        seed(
            &source,
            "max(steps, 1) * step",
            "Double(form.max) - low",
            43,
        ),
    ];
    run_probe("Stepper.swift", "StepperProbe.swift", &versions);
}
