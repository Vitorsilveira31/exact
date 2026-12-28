//! A list kept at its end travels with the field while the keyboard of a simulator opens.
use super::sim_target;
use exact_apple_tool::{
    build::{self, Options, Product},
    root, sdk_tool,
    simulator::Simulator,
    strings,
};
use serde_json::Value;
use std::{fs, process::Command};

/// The largest distance between the list's end and the field in a step, less the one at rest.
fn drift(rows: &[Value], step: u64) -> f64 {
    let gaps = rows.iter().filter(|row| row["step"] == step);
    let gaps: Vec<f64> = gaps.map(|row| row["gap"].as_f64().unwrap()).collect();
    assert!(gaps.len() > 2, "step {step} was not sampled: {gaps:?}");
    let rest = rows.last().unwrap()["gap"].as_f64().unwrap();
    gaps.iter()
        .map(|gap| (gap - rest).abs())
        .fold(0.0, f64::max)
}

fn number(row: &Value, name: &str) -> f64 {
    row[name].as_f64().unwrap()
}

/// The largest distance between the list and the finger from the start of the drag.
fn slip(rows: &[Value]) -> f64 {
    let held: Vec<_> = rows.iter().filter(|row| row["dragging"] == true).collect();
    assert!(held.len() > 10, "the finger did not drag the list");
    let place = |row: &Value| number(row, "shown") + number(row, "finger");
    held.iter()
        .map(|row| (place(row) - place(held[0])).abs())
        .fold(0.0, f64::max)
}

/// Check the release as well as the drag. The presentation offset can still be
/// past the new end when the finger takes over the growing list.
fn settles(rows: &[Value]) {
    let last = rows
        .iter()
        .rposition(|row| row["dragging"] == true)
        .unwrap();
    let excess = |row: &Value| number(row, "shown") - number(row, "limit");
    let start = excess(&rows[last]);
    let travel = &rows[last..];
    let jump = travel
        .windows(2)
        .map(|pair| (excess(&pair[1]) - excess(&pair[0])).abs())
        .fold(0.0, f64::max);
    let end = excess(travel.last().unwrap());
    eprintln!("released {start:.1} past the end, largest step {jump:.1}, settled at {end:.1}");
    assert!(start > 15.0 && jump < start * 0.75 && end.abs() < 1.0);
}

/// How far the content jumps when a new message arrives. The travel of the frames after it is
/// followed back to the frame before it.
fn leap(rows: &[Value]) -> f64 {
    let sent = rows.iter().position(|row| row["acted"] == true).unwrap();
    let (before, after, last) = (&rows[sent - 1], &rows[sent + 3], rows.last().unwrap());
    let to_go = |row: &Value, name: &str| number(row, name) - number(last, name);
    let part = to_go(before, "top") / to_go(after, "top");
    to_go(after, "shown") * part - to_go(before, "shown")
}

#[test]
#[ignore = "opens the keyboard of a dedicated iOS simulator"]
fn a_list_kept_at_its_end_travels_with_the_keyboard() {
    let source = root().join("apple/tool/tests/keyboard/reveal.contract");
    let app = |development, name| {
        let options = Options {
            simulator: true,
            development,
            reference: false,
        };
        build::build_app_from(options, name, &source).unwrap()
    };
    let product = app(false, "keyboard-reveal");
    let seeded = app(true, "keyboard-reveal-seeds");
    let sdk = strings(&["--sdk", "iphonesimulator", "--show-sdk-path"]);
    let sdk = sdk_tool("xcrun", &sdk).unwrap();
    let dir = tempfile::tempdir().unwrap();
    let probe = dir.path().join("reveal.dylib");
    let out = Command::new("xcrun")
        .args(["clang", "-dynamiclib", "-fobjc-arc", "-fmodules"])
        .args(["-isysroot", &sdk, "-target", &sim_target()])
        .arg(root().join("apple/tool/tests/keyboard/Reveal.m"))
        .arg("-o")
        .arg(&probe)
        .output()
        .unwrap();
    let error = String::from_utf8_lossy(&out.stderr);
    assert!(out.status.success(), "{error}");

    let mut sim = Simulator::fresh_named("keyboard-reveal").expect("owned simulator");
    sim.install(&product).unwrap();
    sim.install(&seeded).unwrap();
    let mut run = |product: &Product, arguments: &[&str]| {
        let documents = sim.documents(product).unwrap();
        let report = documents.join("reveal.json");
        if report.exists() {
            fs::remove_file(&report).unwrap();
        }
        let out = Command::new("xcrun")
            .args(["simctl", "launch", "--terminate-running-process", &sim.id])
            .arg(product.identifier.as_str())
            .args(arguments)
            .env("SIMCTL_CHILD_DYLD_INSERT_LIBRARIES", &probe)
            .output()
            .unwrap();
        let answer = String::from_utf8_lossy(&out.stdout);
        let pid = answer.trim().rsplit(' ').next().unwrap().parse();
        let pid = pid.unwrap_or_else(|_| panic!("{answer}{out:?}"));
        sim.adopt(pid);
        let rows = sim.tree_in(&documents, "reveal.json", pid).unwrap();
        rows.as_array().unwrap().clone()
    };
    for args in [&["--back", "--early"][..], &["--back", "--mid", "--cancel"]] {
        let rows = run(&product, args);
        let error = slip(&rows);
        eprintln!("{args:?} drag slipped {error:.1} points");
        assert!(error < 12.0);
        settles(&rows);
    }
    let resize = slip(&run(&product, &["--back", "--early", "--hide-resize"]));
    eprintln!("seeded resize slipped {resize:.1} points");
    assert!(resize > 12.0);
    let rows = run(&product, &[]);
    for (step, motion) in [
        (1, "opening"),
        (2, "closing"),
        (3, "opening again"),
        (4, "closing before it was open"),
    ] {
        let drift = drift(&rows, step);
        eprintln!("{motion}: {drift:.1} points");
        assert!(drift < 40.0, "{motion}: the list was {drift} points off");
    }
    // A mask of the list's new size would cut the rows that still leave.
    assert!(rows.iter().all(|row| row["masked"] == false));

    let jump = drift(&run(&product, &["--drop"]), 1);
    assert!(jump > 100.0, "a jump went unnoticed: {jump}");
    let cut = drift(&run(&product, &["--hide"]), 4);
    assert!(cut > 40.0, "an interrupted jump went unnoticed: {cut}");
    eprintln!("seeded faults: {jump:.1} and {cut:.1} points");
    let masked = run(&seeded, &["--drag", "--applier-seed", "always-masks-paint"]);
    assert!(masked.iter().any(|row| row["masked"] == true));

    let finger = slip(&run(&product, &["--drag"]));
    let loose = slip(&run(&product, &["--drag", "--hide"]));
    eprintln!("a drag: {finger:.1} points off, seeded {loose:.1}");
    assert!(finger < 12.0 && loose > 12.0);

    let send = ["--send", "--short"];
    let message = leap(&run(&product, &send));
    let seed = ["--applier-seed", "reveal-ignores-progress"];
    let sudden = leap(&run(&seeded, &[send, seed].concat()));
    eprintln!("a new message: {message:.1} points, seeded {sudden:.1}");
    assert!(message < 12.0 && sudden > 12.0);
    sim.delete().unwrap();
}
