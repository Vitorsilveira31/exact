//! The backgrounds of runs in a label follow its lines.

use super::{compile_swift_with, repo_root, HARNESS};
use exact_apple_tool::simulator::{simctl, Simulator};
use std::fs;

#[test]
#[ignore = "uses a dedicated iOS simulator for UIKit pixel readback"]
fn run_backgrounds_follow_the_lines_of_a_label() {
    let read = |name: &str| fs::read_to_string(repo_root().join("apple").join(name)).unwrap();
    let sources = [
        "swift/TextMeasurement",
        "swift/FittingWidth",
        "swift/TextMeasureTypography",
        "swift/Typography",
        "swift/TextBox",
        "swift/TextSelectionLayout",
        "swift/TextStyle",
        "fonts/LineHeight",
        "fonts/InlinePill",
    ]
    .map(|name| read(&format!("{name}.swift")));
    let harness = [
        &HARNESS.replace(
            "static func main() {",
            "static func main() {\n    inlinePills()",
        ),
        include_str!("NaturalLines.swift"),
        include_str!("InlinePills.swift"),
    ]
    .concat();
    let tmp = tempfile::tempdir().unwrap();
    let sim = Simulator::fresh_named("inline-pills").expect("owned simulator");
    let run = |seed: Option<(&str, &str)>| {
        let mut files = vec![tmp.path().join("Harness.swift")];
        fs::write(&files[0], &harness).unwrap();
        let mut seeded = seed.is_none();
        for (n, source) in sources.iter().enumerate() {
            let changed = seed.map_or(source.clone(), |(find, replace)| {
                source.replace(find, replace)
            });
            seeded |= changed != *source;
            files.push(tmp.path().join(format!("Source{n}.swift")));
            fs::write(files.last().unwrap(), changed).unwrap();
        }
        assert!(seeded, "{seed:?}");
        let bin = tmp.path().join("inline_pills");
        let files: Vec<_> = files.iter().map(|file| file.as_path()).collect();
        compile_swift_with(&["TYPOGRAPHY"], &files, &bin);
        simctl(&["spawn", &sim.id, bin.to_str().unwrap()])
    };
    let passed = run(None).expect("each pill covers its run");
    assert!(passed.contains("INLINE_PILLS_PASSED"), "{passed}");
    for (find, replace, expected) in [
        (
            "drawInlinePills(self, offset ?? 0)",
            "",
            "FAIL: a line without its pill",
        ),
        (
            "(part.rect.height * scale).rounded() / scale",
            "part.rect.height",
            "FAIL: soft edge",
        ),
        (
            "if part.rtl ? last : first {",
            "if first {",
            "FAIL: right-to-left pill",
        ),
        (
            "if part.rtl ? first : last {",
            "if true {",
            "FAIL: pill corners",
        ),
        (
            "ends[pill.id]?.last = nil",
            "_ = pill",
            "FAIL: shortened pill corners",
        ),
        (", trimmed: true", "", "FAIL: space at a wrap"),
        ("last.pill.id == pill.id", "false", "FAIL: two font sizes"),
        (
            "style.lineBreakMode = .byWordWrapping",
            "_ = style",
            "FAIL: shortened pill",
        ),
    ] {
        let failure = run(Some((find, replace))).expect_err(find).to_string();
        assert!(failure.contains(expected), "{find}: {failure}");
    }
}
