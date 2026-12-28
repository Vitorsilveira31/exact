//! `text-overflow="-exact-middle"` keeps the ending of a file name in a UIKit label.

use super::{compile_swift_with, repo_root, HARNESS};
use exact_apple_tool::simulator::{simctl, Simulator};
use std::fs;
use std::path::PathBuf;

#[test]
#[ignore = "uses a dedicated iOS simulator for UIKit pixel readback"]
fn a_label_keeps_both_ends_of_a_long_file_name() {
    let read = |name: &str| fs::read_to_string(repo_root().join("apple").join(name)).unwrap();
    let harness = HARNESS.replace(
        "static func main() {",
        "static func main() {\n    middleEllipsis()",
    );
    let sources = [
        ["swift/TextMeasurement.swift", "swift/FittingWidth.swift"]
            .map(read)
            .join("\n"),
        read("swift/TextMeasureTypography.swift"),
        [
            "swift/Typography.swift",
            "fonts/NormalBox.swift",
            "fonts/NormalLine.swift",
            "fonts/InlinePill.swift",
            "fonts/PillShape.swift",
            "swift/TextSelectionLayout.swift",
            "fonts/LineHeight.swift",
        ]
        .map(read)
        .join("\n"),
        read("swift/TextBox.swift"),
        read("swift/TextStyle.swift"),
        [&harness, include_str!("NaturalLines.swift")].concat(),
        ["import UIKit\n", include_str!("MiddleEllipsis.swift")].concat(),
    ];
    let tmp = tempfile::tempdir().unwrap();
    let paths: Vec<PathBuf> = (0..sources.len())
        .map(|n| tmp.path().join(format!("Source{n}.swift")))
        .collect();
    for (path, source) in paths.iter().zip(&sources) {
        fs::write(path, source).unwrap();
    }
    let files: Vec<_> = paths.iter().map(PathBuf::as_path).collect();
    let sim = Simulator::fresh_named("middle-ellipsis").expect("owned simulator");
    let run = |flags: &[&str]| {
        let bin = tmp.path().join("middle_ellipsis");
        compile_swift_with(flags, &files, &bin);
        simctl(&["spawn", &sim.id, bin.to_str().unwrap()])
    };
    let passed = run(&["TYPOGRAPHY", "MIDDLE_ELLIPSIS"]).expect("a label that keeps the ending");
    assert!(passed.contains("MIDDLE_ELLIPSIS_PASSED"), "{passed}");
    let failure = run(&["TYPOGRAPHY"])
        .expect_err("a label that cuts the end")
        .to_string();
    assert!(failure.contains("FAIL: the ending"), "{failure}");
    let shifted = &sources[2];
    let centred = shifted.replace("content.origin.x +=", "_ =");
    assert_ne!(centred, *shifted);
    fs::write(&paths[2], centred).unwrap();
    let failure = run(&["TYPOGRAPHY", "MIDDLE_ELLIPSIS"])
        .expect_err("a shortened line left centred")
        .to_string();
    assert!(failure.contains("FAIL: cut line"), "{failure}");
}
