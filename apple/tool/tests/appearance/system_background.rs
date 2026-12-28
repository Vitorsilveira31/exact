#![cfg(target_os = "macos")]

//! The background of a box in a system colour follows the contrast of its view, on Mac Catalyst.

use super::solid_direct_corner_radius::{compile_scene, BOX_HOST};
use exact_apple_tool::root;
use std::{fs, process::Command};

#[test]
fn a_system_background_follows_the_contrast_and_refuses_the_seed() {
    let temp = tempfile::tempdir().unwrap();
    let harness = temp.path().join("Probe.swift");
    let probe = include_str!("SystemBackgroundProbe.swift");
    fs::write(&harness, [BOX_HOST, probe].concat()).unwrap();
    let source = fs::read_to_string(root().join("apple/swift/Style.swift")).unwrap();
    let seeded = source.replacen("    resolveSystemBackground(self, &p)\n", "", 1);
    assert_ne!(seeded, source);
    for (name, source, passes) in [("followed", source, true), ("seeded", seeded, false)] {
        let style = temp.path().join("Style.swift");
        fs::write(&style, source).unwrap();
        let reader = root().join("apple/accent/SystemBackground.swift");
        let bin = temp.path().join(name);
        compile_scene(&[&style, &reader, &harness], &bin, true, true);
        let run = Command::new(bin).output().unwrap();
        let error = String::from_utf8_lossy(&run.stderr);
        assert_eq!(run.status.success(), passes, "{name}: {error}");
    }
}
