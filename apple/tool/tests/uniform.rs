#![cfg(target_os = "macos")]
//! The uniform renderer in an iOS app (LLP 1172.023.007).

#[path = "navigation_forms/observer.rs"]
mod observer;

use exact_apple_tool::{build, simulator::Simulator, Result};
use std::fs;

/// UIKit's views say where a label is, and the screen what the renderer drew beside it: in a list
/// and over it, on a page that a push brings in and that could scroll, in a dialog, and after a press
/// on the page.
#[test]
#[ignore = "builds a UIKit product and drives it on a fresh simulator"]
fn the_drawing_is_where_the_views_are() -> Result<()> {
    let fixture = tempfile::tempdir().map_err(|e| e.to_string())?;
    let entry = fixture.path().join("app.contract");
    fs::write(
        fixture.path().join("app.json"),
        r#"{"app":{"id":"org.example.uniform","name":"Uniform"},"renderer":"uniform"}"#,
    )
    .map_err(|e| e.to_string())?;
    fs::write(&entry, include_str!("uniform/app.contract")).map_err(|e| e.to_string())?;
    let options = build::Options {
        simulator: true,
        development: false,
        reference: false,
    };
    let product = build::build_app_from(options, "uniform", &entry)?;
    let program = fs::read(&product.executable).map_err(|e| e.to_string())?;
    let name = b"the uniform renderer";
    assert!(program.windows(name.len()).any(|part| part == name));
    let device = Simulator::fresh_named("uniform")?;
    observer::install(&device.id, &product.bundle)?;
    let test = include_str!("uniform/Observe.swift").replace("BUNDLE_ID", &product.identifier);
    observer::observe(&device.id, fixture.path(), &test, "UniformTests").map(drop)
}
