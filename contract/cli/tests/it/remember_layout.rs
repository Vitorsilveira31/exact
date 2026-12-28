//! `remember layout … as NAME` and the checks that read the box.

#[test]
fn a_layout_check_names_a_box_remembered_earlier_in_the_test() {
    let steps = |lines: &str| contract::tests(&format!("test \"t\":\n{lines}"));
    let good = "  remember layout \"guide\" as safe\n  expect layout safe right >= layout \"next\" right\n  expect layout \"next\" top == layout safe top + 8 within 0.5\n";
    let json = contract::tests_json(&steps(good).unwrap());
    for step in [
        r#"{"op":"remember-layout","target":"guide","name":"safe","line":2}"#,
        r#"{"op":"expect-layout","remembered":"safe","dimension":"right","comparison":"at-least","value":{"target":"next","dimension":"right"},"line":3}"#,
        r#""value":{"remembered":"safe","dimension":"top","offset":8},"tolerance":0.5,"line":4}"#,
    ] {
        assert!(json.contains(step), "{json}");
    }
    let two = "  remember layout \"a\" as one\n  remember layout \"b\" as two\n";
    for (lines, line, message) in [
        (
            format!("{two}  expect layout \"a\" top == layout thre top\n"),
            4,
            "remembered: `one`, `two`",
        ),
        (
            format!("{two}  expect layout thre top == 1\n"),
            4,
            "remembered: `one`, `two`",
        ),
        (
            format!("  expect layout one top == 1\n{two}"),
            2,
            "remembered: none",
        ),
        (
            format!("{two}test \"next\":\n  expect layout one top == 1\n"),
            5,
            "remembered: none",
        ),
        (
            format!("  remember layout \"a\" as one\n  perf\n    expect layout two top == 1\n"),
            4,
            "remembered: `one`",
        ),
        (
            format!("{two}  remember layout \"c\" as one\n"),
            4,
            "layout `one` is declared twice",
        ),
        (
            "  remember \"guide\" as one\n".into(),
            2,
            "`remember` takes `layout` or `screenshot`",
        ),
        (
            "  remember layout guide as one\n".into(),
            2,
            "a testId in quotes",
        ),
    ] {
        let e = steps(&lines).unwrap_err();
        assert_eq!(e.span.line, line, "{lines}: {e}");
        assert!(e.to_string().contains(message), "{lines}: {e}");
    }
}
