#![cfg(target_os = "macos")]
//! Radial and layered backgrounds, drawn by the Core Animation layers both Apple hosts use.
use exact_apple_tool::root;
use std::{fs, process::Command};

#[test]
fn layers_match_css_colours_and_clip_through_a_resize() {
    let dir = tempfile::tempdir().unwrap();
    let (header, swift) = exact_scene::ADMISSION_HEADERS[0];
    fs::write(dir.path().join("Scene.h"), header).unwrap();
    fs::write(dir.path().join("Scene.swift"), swift).unwrap();
    let sources = ["NativeGradient.swift", "BackgroundLayers.swift"];
    let readers =
        sources.map(|name| fs::read_to_string(root().join("apple/gradient").join(name)).unwrap());
    let cases = [
        ("", "", ""),
        (
            "row.radial >> index & 1 == 0",
            "true",
            "100x60 colours, 160x60 colours",
        ),
        (
            "layer.frame = bottom.bounds",
            "",
            "100x60 colours, 160x60 colours, order",
        ),
        (
            "layer.aim(source.start_x, source.start_y, source.end_x, source.end_y)",
            "",
            "100x60 colours, 160x60 colours",
        ),
        (
            "layer.cornerRadius = bottom.cornerRadius",
            "",
            "100x60 corner, 160x60 corner",
        ),
        (
            "dropFirst(count)",
            "dropFirst(max(count, 1))",
            "leftover, plain again",
        ),
        (
            "min(Int(row.above_count), room)",
            "Int(row.above_count)",
            "count",
        ),
        ("(start.x + end.x) / 2", "0.5", "border"),
        (
            "height: radius * 2)",
            "height: radius)",
            "100x60 conic, 160x60 conic, order",
        ),
        (
            "whole * turns",
            "whole * 0",
            "100x60 short repeats, 160x60 short repeats, seam",
        ),
        (
            "CATransform3DMakeRotation(atan2(dy, dx), 0, 0, 1)",
            "CATransform3DIdentity",
            "100x60 diagonal repeats, 160x60 diagonal repeats",
        ),
        ("old?.removeFromSuperlayer()", "", "plain again"),
    ];
    std::thread::scope(|scope| {
        for (i, (from, to, failures)) in cases.into_iter().enumerate() {
            let (dir, readers) = (dir.path(), &readers);
            scope.spawn(move || {
                let changed = readers.iter().rposition(|r| r.contains(from)).unwrap();
                let case = dir.join(i.to_string());
                fs::create_dir(&case).unwrap();
                for (index, (name, reader)) in sources.iter().zip(readers).enumerate() {
                    let to = if index == changed { to } else { from };
                    fs::write(case.join(name), reader.replace(from, to)).unwrap();
                }
                fs::copy(
                    root().join("apple/tool/tests/BackgroundLayers.swift"),
                    case.join("main.swift"),
                )
                .unwrap();
                let built = Command::new("xcrun")
                    .args(["swiftc", "-swift-version", "5", "-Xcc"])
                    .arg("-DEXACT_BACKGROUND_LAYERS")
                    .args(["-import-objc-header", "../Scene.h", "../Scene.swift"])
                    .args(sources)
                    .args(["main.swift", "-o", "draw"])
                    .current_dir(&case)
                    .output()
                    .unwrap();
                let errors = String::from_utf8_lossy(&built.stderr);
                assert!(built.status.success(), "{errors}");
                let drawn = Command::new(case.join("draw")).output().unwrap();
                assert!(drawn.status.success());
                assert_eq!(
                    String::from_utf8_lossy(&drawn.stdout).trim(),
                    failures,
                    "{from}"
                );
            });
        }
    });
}
