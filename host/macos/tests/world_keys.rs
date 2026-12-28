//! AppKit modifier and keypad keys reach an embedded world by their W3C codes.
#![cfg(target_os = "macos")]
use exact_macos::build::{emit_links, SelectedPlan};
use std::{fs, process::Command};

fn between<'a>(source: &'a str, start: &str, end: &str) -> &'a str {
    let from = source.find(start).unwrap();
    &source[from..from + source[from..].find(end).unwrap()]
}

#[test]
fn world_keys_name_modifiers_and_the_keypad() {
    let input = include_str!("../swift/Input.swift");
    let world = include_str!("../swift/WorldView.swift");
    let table = between(
        input,
        "private let macKeyCodeTable",
        "\n@MainActor private func selectionTabOrigin",
    );
    let keys = between(
        world,
        "  static func worldKey",
        "\n  func drainWorldOutputs",
    );
    // Keep each table and lookup private to its file so all variants compile together.
    let table = table
        .replace("func macKeyCodeToW3C", "private func macKeyCodeToW3C")
        .replace("func macModifier", "private func macModifier");
    let source = format!("import AppKit\n{table}\nenum MacWorldView {{\n{keys}}}\n");
    let dir = tempfile::tempdir().unwrap();
    let mut compiler = Command::new("xcrun");
    compiler.args([
        "swiftc",
        "-swift-version",
        "5",
        "-whole-module-optimization",
    ]);
    let mut add = |name: &str, text: &str| {
        let path = dir.path().join(format!("{name}.swift"));
        fs::write(&path, text).unwrap();
        compiler.arg(path);
    };
    add("main", include_str!("WorldKeys.swift"));
    let mut plan = SelectedPlan::default();
    plan.worlds = true;
    let links = emit_links(&plan).1;
    let forward = between(
        &links,
        "@MainActor func forwardMacWorldKey",
        "\n@MainActor func macWorldsMounted",
    );
    let responder = between(
        world,
        "  override func keyUp",
        "\n  private func postPointer",
    );
    let send = between(world, "  func sendKeyEvent", "\n  func drainWorldOutputs");
    let session = &world[world.find("extension SessionView").unwrap()..];
    add(
        "MacWorldView",
        &format!(
            "import AppKit\n{table}\nfinal class MacWorldView: RecordingWorld {{\n\
             {responder}\n{send}}}\n{session}\n{forward}"
        ),
    );
    for (name, from, to) in [
        ("DigitRow", "\"Numpad\\(i)\"", "\"Digit\\(i)\""),
        ("HeldSide", "flags.rawValue & side != 0", "true"),
        ("HeldCaps", "(.capsLock, 0)", "(.shift, 0)"),
    ] {
        assert!(source.contains(from), "{from}");
        add(
            name,
            &source.replace("MacWorldView", name).replace(from, to),
        );
    }
    let binary = dir.path().join("keys");
    assert!(compiler.arg("-o").arg(&binary).status().unwrap().success());
    assert!(Command::new(binary).status().unwrap().success());
}
