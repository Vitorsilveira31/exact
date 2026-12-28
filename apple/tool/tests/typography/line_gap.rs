//! Labels, paragraphs, editors and the worker agree on the lines of a font with a gap.

use super::{compile_swift_with, repo_root, HARNESS};
use exact_apple_tool::simulator::{simctl, Simulator};
use std::fs;
use std::path::PathBuf;

const MEASURE: usize = 1;
const LABELS: usize = 2;
const WORKER: usize = 3;
const HOOK: usize = 4;

#[test]
#[ignore = "uses a dedicated iOS simulator for UIKit measurement and pixel readback"]
fn every_line_has_the_height_that_its_fonts_give() {
    let read = |name: &str| fs::read_to_string(repo_root().join("apple").join(name)).unwrap();
    let worker = read("worker/CoreTextMeasure.swift");
    let host = worker
        .find("private final class WorkerHostAssocKey")
        .unwrap();
    let hooks = worker
        .find("@inline(__always) private func workerLabelText")
        .unwrap();
    let sources = [
        ["TextMeasurement", "FittingWidth"]
            .map(|name| read(&format!("swift/{name}.swift")))
            .join("\n"),
        read("swift/TextMeasureTypography.swift"),
        [
            "swift/Typography",
            "swift/TextBox",
            "swift/TextSelectionLayout",
            "fonts/LineHeight",
            "fonts/NormalBox",
            "fonts/NormalLine",
            "fonts/LineRoom",
        ]
        .map(|name| read(&format!("{name}.swift")))
        .join("\n"),
        [&worker[..host], &worker[hooks..]].concat(),
        [
            "import UIKit\n",
            &read("worker/NormalLine.swift"),
            &read("worker/PrewrapHints.swift"),
            &read("worker/LineRoom.swift"),
        ]
        .concat(),
        read("swift/TextStyle.swift"),
        [
            &HARNESS.replace(
                "static func main() {",
                "static func main() {\n    lineGaps()",
            ),
            include_str!("NaturalLines.swift"),
            include_str!("LineGap.swift"),
            include_str!("MixedLines.swift"),
            include_str!("LineRoom.swift"),
            include_str!("../../../tests/swift/NarrowestWidths.swift"),
        ]
        .concat(),
    ];
    let tmp = tempfile::tempdir().unwrap();
    let sim = Simulator::fresh_named("line-gap").expect("owned simulator");
    let run = |flags: &[&str], changed: Option<(usize, String)>| {
        let paths: Vec<PathBuf> = (0..sources.len())
            .map(|n| tmp.path().join(format!("Source{n}.swift")))
            .collect();
        for (n, path) in paths.iter().enumerate() {
            let seeded = changed.as_ref().filter(|(at, _)| *at == n).map(|(_, s)| s);
            fs::write(path, seeded.unwrap_or(&sources[n])).unwrap();
        }
        let bin = tmp.path().join("line_gap");
        let files: Vec<_> = paths.iter().map(PathBuf::as_path).collect();
        compile_swift_with(flags, &files, &bin);
        simctl(&["spawn", &sim.id, bin.to_str().unwrap()])
    };
    let text = &["TYPOGRAPHY", "FIELD"][..];
    for flags in [text, &["TYPOGRAPHY", "FIELD", "NATIVE_HINTS"]] {
        let passed = run(flags, None).expect("labels, editors and the worker agree");
        assert!(passed.contains("LINE_GAP_PASSED"), "{passed}");
    }

    for (at, find, replace, expected) in [
        (
            LABELS,
            "CTFontGetLeading(font) > 0",
            "CTFontGetLeading(font) > 99",
            "FAIL: line gap over",
        ),
        (
            LABELS,
            "label.font, line, label",
            "label.font, height, label",
            "FAIL: line gap drew",
        ),
        (
            LABELS,
            "strutted(paragraph, platformFont(id))",
            "paragraph",
            "FAIL: mixed line",
        ),
        (
            LABELS,
            "if line == nil { content = strutted(content, label.font) }",
            "",
            "FAIL: mixed line",
        ),
        (
            LABELS,
            "return lines.draw(rect.origin)",
            "",
            "FAIL: mixed line",
        ),
        (
            LABELS,
            "fonts.contains(where: { CTFontGetLeading($0) > 0 })",
            "false",
            "FAIL: mixed line",
        ),
        (
            LABELS,
            "container.maximumNumberOfLines > 1, ",
            "false, ",
            "FAIL: mixed line",
        ),
        (
            LABELS,
            "baselineOffset.pointee = box.above",
            "",
            "FAIL: mixed line",
        ),
        (
            LABELS,
            "height == 0 || font.leading <= 0",
            "true",
            "FAIL: text area",
        ),
        (
            LABELS,
            "guard height > 0, height ==",
            "guard height < 0, height ==",
            "FAIL: text area",
        ),
        (
            LABELS,
            ") ?? normalLineHeight(font)",
            ")",
            "FAIL: line gap below",
        ),
        (
            MEASURE,
            "let own = p.field != 0",
            "let own = false",
            "FAIL: field 1",
        ),
        (
            WORKER,
            "return trimWorkerMetrics(paragraph, metrics, resolveFont(paragraph.strut))",
            "return metrics",
            "FAIL: worker trim",
        ),
        (
            LABELS,
            "(label.attributedText, label.numberOfLines) = (content, numberOfLines)",
            "(label.attributedText, label.numberOfLines) = (content, numberOfLines)
             label.lineBreakMode = .byTruncatingTail",
            "FAIL: projected lines",
        ),
        (
            WORKER,
            "field: paragraph.field != 0)\n          if",
            "field: false)\n          if",
            "FAIL: field",
        ),
        (
            WORKER,
            "ctFont, field: paragraph.field != 0",
            "ctFont, field: false",
            "FAIL: field",
        ),
        (
            MEASURE,
            "paragraph = strutted(paragraph, resolveFont(p.strut))",
            "",
            "FAIL: mixed line",
        ),
        (
            HOOK,
            "text = strutted(content, strut)",
            "",
            "FAIL: worker mixed line",
        ),
        (
            WORKER,
            "clamp == 0 && !boxes",
            "clamp == 0",
            "FAIL: worker mixed line",
        ),
        (
            WORKER,
            "boxes && oneLine ? 1_000_000 : maxW",
            "maxW",
            "FAIL: one line of mixed text",
        ),
        (
            WORKER,
            "first = box.above",
            "first = baseAscender",
            "FAIL: worker mixed line",
        ),
        (
            WORKER,
            "spacing, lineHeight: height",
            "spacing",
            "FAIL: worker line height",
        ),
        (
            WORKER,
            "floor((fixedLH + a.rounded() - d.rounded()) / 2)",
            "a + (fixedLH - a - d) / 2",
            "FAIL: worker line gap over",
        ),
        (
            HOOK,
            "func workerNormalLine",
            "func unusedLine",
            "FAIL: worker line gap over",
        ),
        (
            WORKER,
            "(offer.sign == .plus || nowrap || preserveNoWrap)",
            "true",
            "FAIL: off-main: latin",
        ),
        (
            WORKER,
            "wrap: offer == 0 ? paragraph.wrap : 0",
            "wrap: 0",
            "FAIL: off-main: one word",
        ),
        (
            HOOK,
            "func workerParagraph",
            "func unusedParagraph",
            "FAIL: off-main: a pre-wrapped path",
        ),
        (
            MEASURE,
            "paragraph, gap)",
            "paragraph, 0)",
            "FAIL: line room over",
        ),
        (
            LABELS,
            "paragraphText(content, white), gap)",
            "paragraphText(content, white), 0)",
            "FAIL: line room drew",
        ),
        (
            LABELS,
            "spaceLines(paragraph, gap)",
            "spaceLines(paragraph, 0)",
            "FAIL: line room drew",
        ),
        (
            LABELS,
            "? wholeLines(fit, line, gap)",
            "? wholeLines(fit, line, 0)",
            "FAIL: line room drew",
        ),
        (
            LABELS,
            "fixedLine(height) ?? normalLineHeight(font)",
            "height ?? normalLineHeight(font)",
            "FAIL: line room between",
        ),
        (
            LABELS,
            "?.lineSpacing = lineRoom(height)",
            "?.lineSpacing = 0",
            "FAIL: text area with room",
        ),
        (
            LABELS,
            "? nil : CGFloat(line) / 64",
            "? nil : nil",
            "FAIL: line room over",
        ),
        (
            WORKER,
            "if gap > 0 {",
            "if false {",
            "FAIL: worker line room",
        ),
        (
            WORKER,
            "lines + gap * CGFloat(n - 1)",
            "lines",
            "FAIL: worker line room",
        ),
        (
            MEASURE,
            "minimum ? width : Float(measured.width)",
            "Float(measured.width)",
            "FAIL: main thread: a clamp that hides it",
        ),
    ] {
        let seed = sources[at].replace(find, replace);
        assert_ne!(seed, sources[at], "{find}");
        let failure = run(text, Some((at, seed)))
            .expect_err("a changed line gap")
            .to_string();
        assert!(failure.contains(expected), "{find}: {failure}");
    }
}
