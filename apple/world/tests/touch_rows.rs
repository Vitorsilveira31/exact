//! The rows that VoiceOver reads on iOS (LLP 1009 D15). Mac Catalyst runs the UIKit view itself
//! without a simulator.
#![cfg(target_os = "macos")]
use std::{fs, path::Path, process::Command};

#[test]
fn each_visible_row_is_an_element_that_keeps_its_place() {
    let source = [
        include_str!("../../surface/swift/TouchReader.swift"),
        include_str!("swift/TouchRows.swift"),
    ]
    .join("\n");
    // Each is the source with one fault, under names of its own.
    let variants = [
        ("Whole", "", ""),
        (
            "Once",
            "accessibilityValue = nil\n",
            "if reader.rows != nil { return }\n",
        ),
        (
            "NewElements",
            "reader.rows ?? []",
            "[UIAccessibilityElement]()",
        ),
        (
            "NoEmptyCursorRow",
            "marked || !line.isEmpty",
            "!line.isEmpty",
        ),
        ("NextRow", "1) > start", "1) >= start"),
        ("StaysRows", "reader.rows = nil", ""),
    ];
    let dir = Path::new(env!("CARGO_TARGET_TMPDIR")).join("touch-rows");
    fs::create_dir_all(&dir).unwrap();
    let sdk = Command::new("xcrun")
        .args(["--sdk", "macosx", "--show-sdk-path"])
        .output()
        .unwrap();
    let sdk = String::from_utf8(sdk.stdout).unwrap();
    let sdk = sdk.trim();
    let support = format!("{sdk}/System/iOSSupport");
    let arch = if cfg!(target_arch = "x86_64") {
        "x86_64"
    } else {
        "arm64"
    };
    let include = Path::new(env!("CARGO_MANIFEST_DIR")).join("include");
    let bridge = ["exact_world.h", "exact_world_surface.h"]
        .map(|name| format!("#include \"{}\"\n", include.join(name).display()));
    fs::write(dir.join("bridge.h"), bridge.concat()).unwrap();
    let mut compiler = Command::new("xcrun");
    compiler
        .args(["--sdk", "macosx", "swiftc", "-sdk", sdk, "-target"])
        .arg(format!("{arch}-apple-ios17.0-macabi"))
        .args(["-F", &format!("{support}/System/Library/Frameworks")])
        .args(["-L", &format!("{support}/usr/lib")])
        .args(["-swift-version", "5", "-import-objc-header", "bridge.h"])
        .current_dir(&dir);
    let mut add = |name: &str, text: &str| {
        fs::write(dir.join(format!("{name}.swift")), text).unwrap();
        compiler.arg(format!("{name}.swift"));
    };
    let mut runs = String::from("import UIKit\nMainActor.assumeIsolated {\n");
    for (name, from, to) in variants {
        assert!(source.contains(from), "{from}");
        let mut seeded = source.replacen(from, to, 1);
        for word in ["SurfaceView", "SurfaceReader", "SurfaceBase", "rowsAreRead"] {
            seeded = seeded.replace(word, &format!("{word}{name}"));
        }
        add(name, &seeded);
        let right = name == "Whole";
        runs += &format!("  precondition(rowsAreRead{name}() == {right}, \"{name}\")\n");
    }
    let read = "@_cdecl(\"exact_world_read\") func heard(_: OpaquePointer, _: Bool) {}\n";
    add("main", &format!("{runs}}}\n{read}"));
    assert!(compiler.args(["-o", "rows"]).status().unwrap().success());
    assert!(Command::new(dir.join("rows")).status().unwrap().success());
}
