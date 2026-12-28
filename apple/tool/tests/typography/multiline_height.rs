use super::*;

#[test]
#[ignore = "uses a dedicated iOS simulator for UIKit measurement and pixel readback"]
fn multiline_line_height_measurement_matches_rendered_label() {
    let tm_src = ["TextMeasurement", "FittingWidth"]
        .map(|name| {
            fs::read_to_string(repo_root().join(format!("apple/swift/{name}.swift"))).unwrap()
        })
        .join("\n");
    // Observe the platform call only in the compiled test copy.
    assert_eq!(tm_src.matches("CFStringTokenizerCreate(").count(), 1);
    let tm_src = tm_src.replace("CFStringTokenizerCreate(", "countTokenization(");
    let tmt_src =
        fs::read_to_string(repo_root().join("apple/swift/TextMeasureTypography.swift")).unwrap();
    let ts_src = fs::read_to_string(repo_root().join("apple/swift/TextStyle.swift")).unwrap();
    let tmp = tempfile::tempdir().unwrap();
    let tm_path = tmp.path().join("TextMeasurement.swift");
    let tmt_path = tmp.path().join("TextMeasureTypography.swift");
    let typo_path = tmp.path().join("Typography.swift");
    let ts_path = tmp.path().join("TextStyle.swift");
    let harness_path = tmp.path().join("Harness.swift");
    let bin = tmp.path().join("multiline_measure_check");

    fs::write(&tm_path, &tm_src).unwrap();
    fs::write(&tmt_path, &tmt_src).unwrap();
    let typo_src: String = [
        "swift/Typography",
        "swift/TextBox",
        "swift/TextSelectionLayout",
        "fonts/LineHeight",
    ]
    .map(|name| fs::read_to_string(repo_root().join(format!("apple/{name}.swift"))).unwrap())
    .join("\n");
    fs::write(&typo_path, &typo_src).unwrap();
    fs::write(&ts_path, &ts_src).unwrap();
    let harness = [HARNESS, include_str!("NaturalLines.swift")].concat();
    fs::write(&harness_path, harness).unwrap();
    compile_swift(
        &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
        &bin,
    );

    let sim = Simulator::fresh_named("multiline-height").expect("owned simulator");
    let run = |path: &Path| simctl(&["spawn", &sim.id, path.to_str().unwrap()]);
    let stdout = run(&bin).expect("multiline measurement and label geometry agree");
    assert!(
        stdout.contains("MULTILINE_LINE_HEIGHT_MEASURE_PASSED"),
        "missing pass marker in {stdout}"
    );

    for (find, replace, failure_text) in [
        (
            "context.translateBy(x: 0, y: offset)",
            "_ = offset",
            "FAIL: baseline ink",
        ),
        (
            "floor((height + font.ascender.rounded() + font.descender.rounded()) / 2)",
            "(height + font.ascender + font.descender) / 2",
            "FAIL: explicit line",
        ),
        (
            "if bottom > bounds.maxY",
            "if bottom < bounds.maxY",
            "FAIL: descenders",
        ),
        (
            "if top < bounds.minY",
            "if top > bounds.minY",
            "FAIL: stacked accents",
        ),
        (
            "if fit > 0, content.height - fit > tolerance {",
            "if fit > 0, false {",
            "FAIL: extra height moved ink",
        ),
        (
            "bounds = styled.selectionBounds(for: display)",
            "bounds = styled.textContentBounds",
            "FAIL: extra height moved caret",
        ),
        (
            "over = font.capHeight",
            "over = font.ascender",
            "FAIL: trimmed height",
        ),
        (
            "editor.typingAttributes[.kern] = attributes[.kern]",
            "",
            "FAIL: editor lines",
        ),
        (
            "let padding = insets.top + insets.bottom",
            "let padding = CGFloat.zero",
            "FAIL: padded text needs the full last line",
        ),
    ] {
        let seed = typo_src.replace(find, replace);
        assert_ne!(seed, typo_src);
        fs::write(&typo_path, seed).unwrap();
        let changed = tmp.path().join("changed_text_box");
        compile_swift(
            &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
            &changed,
        );
        let failure = run(&changed).expect_err("text box regression").to_string();
        assert!(failure.contains(failure_text), "{failure}");
    }
    fs::write(&typo_path, &typo_src).unwrap();

    let admission = "else if (0..<text.length).allSatisfy";
    for (find, replace, expected) in [
        (
            admission,
            "else if false && (0..<text.length).allSatisfy",
            "simple words allocated a tokenizer",
        ),
        (
            admission,
            "else if true || (0..<text.length).allSatisfy",
            "native line breaks required",
        ),
        (
            "if let held = breaks {",
            "if let held = breaks, false {",
            "different rows rebuilt the native tokenizer",
        ),
        (
            "CFStringTokenizerSetString(held, text, range)",
            "",
            "reused stale breaks",
        ),
        (
            "defer { CFStringTokenizerSetString(tokens, \"\" as CFString, CFRange()) }",
            "",
            "retained the last paragraph",
        ),
    ] {
        let changed = tm_src.replace(find, replace);
        assert_ne!(changed, tm_src);
        fs::write(&tm_path, changed).unwrap();
        let breaks = tmp.path().join("changed_breaks");
        compile_swift(
            &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
            &breaks,
        );
        let message = run(&breaks).expect_err("changed line breaking").to_string();
        assert!(message.contains(expected), "{message}");
    }

    let folded = tm_src.replace("offer == 0 && offer.sign == .plus", "offer == 0");
    assert_ne!(folded, tm_src);
    let unbounded = tmp.path().join("unbounded");
    fs::write(&tm_path, folded).unwrap();
    compile_swift(
        &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
        &unbounded,
    );
    let failure = run(&unbounded)
        .expect_err("an unconstrained min-content offer must keep the paragraph on one line")
        .to_string();
    assert!(failure.contains("FAIL: min-content"), "{failure}");
    fs::write(&tm_path, &tm_src).unwrap();

    let rounded_boxes = tmt_src.replace("return Float(value) }", "return Float(ceil(value)) }");
    assert_ne!(rounded_boxes, tmt_src);
    let boxes = tmp.path().join("rounded_boxes");
    fs::write(&tmt_path, rounded_boxes).unwrap();
    compile_swift(
        &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
        &boxes,
    );
    let failure = run(&boxes)
        .expect_err("rounding individual line boxes must move the last row")
        .to_string();
    assert!(failure.contains("FAIL: fractional rows"), "{failure}");

    let whole_points = tmt_src.replace("ceil(value * scale) / scale", "ceil(value)");
    assert_ne!(whole_points, tmt_src);
    let rounded = tmp.path().join("whole_points");
    fs::write(&tmt_path, whole_points).unwrap();
    compile_swift(
        &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
        &rounded,
    );
    let failure = run(&rounded)
        .expect_err("rounding to points must change the natural height")
        .to_string();
    assert!(failure.contains("FAIL: natural height"), "{failure}");

    let no_breaks = tmt_src.replace("hyphenate: hyphenate", "hyphenate: false");
    assert_ne!(no_breaks, tmt_src);
    let without_breaks = tmp.path().join("without_breaks");
    fs::write(&tmt_path, no_breaks).unwrap();
    compile_swift(
        &[&tm_path, &tmt_path, &typo_path, &ts_path, &harness_path],
        &without_breaks,
    );
    let failure = run(&without_breaks)
        .expect_err("measurement must hyphenate")
        .to_string();
    assert!(failure.contains("FAIL: native height"), "{failure}");

    // W1 seed: restoring positive baselineOffset in measurement attributes must fail.
    let seed_anchor = "if useBounds, height != nil { built[.baselineOffset] = 0 }";
    let seeded_tmt = tmt_src.replacen(seed_anchor, "", 1);
    assert_ne!(
        seeded_tmt, tmt_src,
        "W1 TextMeasureTypography baselineOffset seed anchor must exist"
    );
    let seeded_tmt_path = tmp.path().join("TextMeasureTypographySeed.swift");
    let seeded_bin = tmp.path().join("multiline_measure_seed");
    fs::write(&seeded_tmt_path, &seeded_tmt).unwrap();
    compile_swift(
        &[
            &tm_path,
            &seeded_tmt_path,
            &typo_path,
            &ts_path,
            &harness_path,
        ],
        &seeded_bin,
    );
    let failure = run(&seeded_bin)
        .expect_err("the old measurement must miscount lines")
        .to_string();
    assert!(
        failure.contains("exit status: 2") && failure.contains("FAIL: height mismatch"),
        "unexpected failure with the old measurement: {failure}"
    );
}
