//! `font-variant-caps`, `-exact-allows-tightening` and `-exact-symbol-variant` on UIKit.

use super::{compile_swift_with, repo_root, HARNESS};
use exact_apple_tool::simulator::{simctl, Simulator};
use std::fs;
use std::path::PathBuf;

#[test]
#[ignore = "uses a dedicated iOS simulator for UIKit measurement and pixel readback"]
fn a_label_draws_small_capitals_and_tightens_a_line_that_is_cut() {
    let read = |name: &str| fs::read_to_string(repo_root().join("apple").join(name)).unwrap();
    let worker = read("worker/CoreTextMeasure.swift");
    let host = worker
        .find("private final class WorkerHostAssocKey")
        .unwrap();
    let hooks = worker
        .find("@inline(__always) private func workerLabelText")
        .unwrap();
    let harness = HARNESS
        .replace(include_str!("../../../fonts/FaceOptionsStub.swift"), "")
        .replace(
            "static func main() {",
            "static func main() {\n    faceOptions()",
        );
    let labels = [
        "swift/Typography.swift",
        "swift/TextBox.swift",
        "swift/TextSelectionLayout.swift",
        "fonts/LineHeight.swift",
    ]
    .map(read)
    .join("\n");
    let sources = |labels: &str, options: String, variants: String| {
        [
            ["swift/TextMeasurement.swift", "swift/FittingWidth.swift"]
                .map(read)
                .join("\n"),
            read("swift/TextMeasureTypography.swift"),
            labels.into(),
            [&worker[..host], &worker[hooks..]].concat(),
            format!("import UIKit\n{}", read("worker/PrewrapHints.swift")),
            read("swift/TextStyle.swift"),
            [&harness, include_str!("NaturalLines.swift")].concat(),
            options,
            variants,
            [
                include_str!("FaceOptions.swift"),
                &read("numerals/NumericLabel.swift"),
                &read("numerals/NumericText.swift"),
            ]
            .join("\n"),
        ]
    };
    let options = read("fonts/FaceOptions.swift");
    let variants = read("image-pipeline/SymbolVariant.swift");
    let tmp = tempfile::tempdir().unwrap();
    let sim = Simulator::fresh_named("mo-numeric").expect("owned simulator");
    let run = |sources: [String; 10]| {
        let paths: Vec<PathBuf> = (0..sources.len())
            .map(|n| tmp.path().join(format!("Source{n}.swift")))
            .collect();
        for (path, source) in paths.iter().zip(&sources) {
            fs::write(path, source).unwrap();
        }
        let files: Vec<_> = paths.iter().map(PathBuf::as_path).collect();
        let bin = tmp.path().join("face_options");
        compile_swift_with(&["TYPOGRAPHY"], &files, &bin);
        simctl(&["spawn", &sim.id, bin.to_str().unwrap()])
    };
    let passed = run(sources(&labels, options.clone(), variants.clone())).expect("face options");
    assert!(passed.contains("FACE_OPTIONS_PASSED"), "{passed}");

    let changed = |source: &str, find: &str, replace: &str| {
        assert!(source.contains(find), "{find}");
        source.replace(find, replace)
    };
    for (sources, expected) in [
        (
            sources(
                &changed(
                    &labels,
                    "if let numeric = numericType(host, id)",
                    "if let numeric = Optional<UIView.Type>.none",
                ),
                options.clone(),
                variants.clone(),
            ),
            "FAIL: numeric presenter",
        ),
        (
            sources(
                &labels,
                changed(&options, "numeric & 6 != 0", "false"),
                variants.clone(),
            ),
            "FAIL: small capitals",
        ),
        (
            sources(
                &changed(&labels, "applyTightening(label, row?.numeric ?? 0)", ""),
                options.clone(),
                variants.clone(),
            ),
            "FAIL: tightened",
        ),
        (
            sources(
                &labels,
                options.clone(),
                changed(&variants, "return load(plain)", "return nil"),
            ),
            "FAIL: symbol",
        ),
    ] {
        let failure = run(sources).expect_err(expected).to_string();
        assert!(failure.contains(expected), "{expected}: {failure}");
    }
}
