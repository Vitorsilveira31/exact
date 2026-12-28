/// The `style=` hint's suggestion is read back as a node's attributes and compiled: what it
/// suggests must compile.
#[test]
fn the_style_hint_suggests_only_what_compiles() {
    let hint = |style: &str| {
        let src = format!("component A\n  view\n    text \"a\" style={style:?}\n");
        let e = contract::compile(&src).expect_err("`style=` is refused");
        let message = e.to_string();
        assert!(message.contains("has no attribute `style`"), "{message}");
        message
    };
    let compiles = |node: &str| {
        let src = format!("style Title\n  font-weight=600\n\ncomponent A\n  view\n    {node}\n");
        contract::compile(&src).unwrap_or_else(|e| panic!("{node}: {e}"));
    };
    let suggested = |message: &str, lead: &str| -> String {
        let at = message
            .find(lead)
            .unwrap_or_else(|| panic!("{lead:?} in {message}"))
            + lead.len();
        message[at..].split('`').next().unwrap().to_string()
    };
    for (style, attrs) in [
        // Split at `;` outside quotes and parentheses (a string attribute
        // keeps CSS's quotes, as a quoted family name does).
        (
            "font-family: \"Helvetica Neue\", Arial; color: red",
            "font-family=\"\\\"Helvetica Neue\\\", Arial\" color=\"red\"",
        ),
        (
            "aria-label: \"Save; later\"; color: red",
            "aria-label=\"\\\"Save; later\\\"\" color=\"red\"",
        ),
        (
            "aria-label: f(a; b); width: calc(100% - 16px)",
            "aria-label=\"f(a; b)\" width=\"calc(100% - 16px)\"",
        ),
        // `!important` is dropped from a property written once.
        (
            "color: red !important; padding: 8px ! important",
            "color=\"red\" padding=\"8px\"",
        ),
        (
            "font-size: 14px; font-weight: 600; line-height: 1.4",
            "font-size=\"14px\" font-weight=600 line-height=1.4",
        ),
        // String shorthands keep quotes even when their CSS value is a number.
        ("border: 0", "border=\"0\""),
        ("border-top: 0", "border-top=\"0\""),
        ("border-right: 0", "border-right=\"0\""),
        ("border-bottom: 0", "border-bottom=\"0\""),
        ("border-left: 0", "border-left=\"0\""),
        ("columns: 2", "columns=\"2\""),
        ("columns: 1", "columns=\"1\""),
        ("columns: 65535", "columns=\"65535\""),
        ("columns: 02", "columns=\"02\""),
        ("columns: 12px", "columns=\"12px\""),
        ("column-rule: 0", "column-rule=\"0\""),
        (
            "column-count: 2; column-rule-width: 0; padding: 8",
            "column-count=2 column-rule-width=0 padding=8",
        ),
        // A custom property is not an attribute; the others are.
        ("--gap: 8px; padding: 8px", "padding=\"8px\""),
        // A plain number is unquoted, as the lexer wants it.
        (
            "-exact-press-opacity: 0.97; opacity: 0.5; flex: 1; color: red",
            "-exact-press-opacity=0.97 opacity=0.5 flex=1 color=\"red\"",
        ),
    ] {
        let message = hint(style);
        assert_eq!(
            suggested(&message, "write the declarations as attributes, `"),
            attrs,
            "{style}: {message}"
        );
        compiles(&format!("text \"a\" {attrs}"));
    }
    let message = hint("Title");
    assert_eq!(suggested(&message, "write `"), "class=Title");
    compiles("text \"a\" class=Title");
    // No rewrite for properties that may overlap, which CSS resolves by
    // importance and order and attributes do not: one written twice, a
    // shorthand beside a longhand of its own, by prefix or by family.
    for style in [
        "padding: 8px !important; padding: 0",
        "padding: 8px; padding: 0",
        "padding-left: 16px !important; padding: 0",
        "flex-direction: column; flex: 1 !important",
        "border-top: 1px solid red; border-top-left-radius: 8px",
        "border-radius: 8px; border-top-left-radius: 0",
        "font: 14px Inter; line-height: 1.4",
        "top: 4px; inset: 0",
        "row-gap: 4px; gap: 8px",
    ] {
        let message = hint(style);
        assert!(!message.contains("write "), "{style}: {message}");
        assert!(
            message.contains("a look nodes share is a `style Name` block"),
            "{style}: {message}"
        );
    }
    // Nothing to suggest: a custom property alone, a name with a quote or
    // brace, a reserved word.
    for style in [
        "--gap: 8px",
        "a\"b: 1",
        "a{b}: 1",
        "none",
        "if",
        "true",
        "8px",
    ] {
        let message = hint(style);
        assert!(!message.contains("write "), "{style}: {message}");
        assert!(
            message.contains("a look nodes share is a `style Name` block"),
            "{style}: {message}"
        );
    }
}

#[test]
fn the_style_hint_keeps_importance_for_properties_with_shared_rows() {
    for (a, b) in [
        ("padding-inline: 8px", "padding-left: 4px"),
        ("padding-inline-start: 8px", "padding-left: 4px"),
        ("margin-inline-end: 4px", "margin-right: 8px"),
        ("border-color: red", "border-bottom-color: blue"),
        ("border-width: 2px", "border-top: 1px solid red"),
        ("border-top: 1px solid red", "border-color: blue"),
        ("animation: pulse 1s", "animation-duration: 2s"),
        ("animation-duration: 1s", "animation-duration: 2s"),
    ] {
        for (first, last) in [(a, b), (b, a)] {
            let style = format!("{first} !important; {last}");
            let src = format!("component A\n  view\n    text \"a\" style={style:?}\n");
            let e = contract::compile(&src).unwrap_err();
            assert_eq!(e.id, "lower-unknown-attr");
            assert!(!e.message.contains("write "), "{style}: {e}");
            assert!(e
                .message
                .contains("a look nodes share is a `style Name` block"));
        }
    }
    // Distinct animation longhands compose into parts of one row without competing.
    let app = |attrs: &str| {
        format!("keyframes pulse\n  to opacity=0\ncomponent A\n  view\n    text \"a\" {attrs}\n")
    };
    let longhands: Vec<_> = exact_motion::animation::LONGHANDS
        .into_iter()
        .zip([
            "pulse", "1s", "linear", "0s", "infinite", "reverse", "both", "paused",
        ])
        .collect();
    for (i, a) in longhands.iter().enumerate() {
        for b in &longhands[i + 1..] {
            for ((first, x), (last, y)) in [(a, b), (b, a)] {
                for importance in ["", " !important"] {
                    let style = format!("{first}: {x}{importance}; {last}: {y}");
                    let e = contract::compile(&app(&format!("style={style:?}"))).unwrap_err();
                    let attrs = format!("{first}=\"{x}\" {last}=\"{y}\"");
                    assert!(
                        e.message
                            .contains(&format!("write the declarations as attributes, `{attrs}`")),
                        "{style}: {e}"
                    );
                    contract::compile(&app(&attrs)).unwrap_or_else(|e| panic!("{attrs}: {e}"));
                }
            }
        }
    }
}

#[test]
fn the_style_hint_does_not_turn_invalid_column_counts_into_widths() {
    let app = |attrs: &str| format!("component A\n  view\n    text \"a\" {attrs}\n");
    for value in ["2.0", "2.5", "2.", "0.5", "0", "65536"] {
        let style = format!("columns: {value}");
        let e = contract::compile(&app(&format!("style={style:?}"))).unwrap_err();
        let attrs = format!("columns={value}");
        assert!(
            e.message
                .contains(&format!("write the declarations as attributes, `{attrs}`")),
            "{style}: {e}"
        );
        contract::compile(&app(&attrs)).expect_err("invalid counts must remain refused");
    }
}
