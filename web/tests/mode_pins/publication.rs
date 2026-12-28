use super::*;

#[test]
#[ignore = "browser publication matrix"]
fn changing_modes_publish_engine_readings() {
    let out = std::path::PathBuf::from(
        std::env::var_os("EXACT_MODE_PINS_OUT").expect("browser publication directory"),
    );
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    let originals = Path::new(env!("CARGO_MANIFEST_DIR")).join("../session/tests/style_origins");
    let original = std::fs::read_to_string(originals.join("selection.contract")).unwrap();
    let design = std::fs::read_to_string(originals.join("selection.forma")).unwrap();
    assert_eq!(original.matches(PIN).count(), 1);
    let compact_source = original.replacen(PIN, "-exact-mode=\"density=compact\"", 1);
    fixture(&app, &compact_source);
    std::fs::write(app.join("app.forma"), &design).unwrap();
    let compact = build(&app, &out.join("compact"), false);
    paints(&compact, "mode", "4px").unwrap();
    for on in [false, true] {
        let declaration = "state on = false";
        assert_eq!(original.matches(declaration).count(), 1);
        let source = original.replacen(declaration, &format!("state on = {on}"), 1);
        fixture(&app, &source);
        std::fs::write(app.join("app.forma"), &design).unwrap();
        let expected = readings(&app, &["mode"]);
        std::fs::write(out.join(format!("full-{on}.json")), expected.to_string()).unwrap();
        for development in [false, true] {
            build(
                &app,
                &out.join(format!("full-{on}-{development}")),
                development,
            );
        }
    }

    let source = format!(
        "component App\n  state on = false\n  action flip\n    on = !on\n  view\n    column\n{FLIP}      column {PIN} gap=\"space\" testId=\"boundary\"\n        column\n          column\n            column gap=\"held\" testId=\"deep\"\n        column -exact-mode=\"density=compact\" gap=\"space\" testId=\"nearer\"\n        column -exact-mode=\"tone=strong\" gap=\"mix\" testId=\"inner\"\n          column gap=\"mix\" testId=\"below\"\n        for item in [\"one\", \"two\"] key=item\n          column -exact-mode=(item == \"one\" ? \"tone=strong\" : \"tone=soft\") gap=\"mix\" testId=item\n        if on\n          column -exact-mode=\"tone=strong\" gap=\"mix\" testId=\"late\"\n      text \"const stamp=JSON.stringify(prepared);\" testId=\"authored\"\n"
    );
    let design = design.replace(
        "  density = compact | roomy\n",
        "  density = compact | roomy\n  tone = soft | strong\n  board = matte | gloss\n",
    ) + "  mix = small\n    when density=roomy tone=strong: 12px\n  held = small\n    when density=roomy: large\n    when board=gloss density=roomy: 16px\n";
    let ids = [
        "boundary", "deep", "nearer", "inner", "below", "one", "two", "late",
    ];
    for on in [false, true] {
        assert_eq!(source.matches("state on = false").count(), 1);
        fixture(
            &app,
            &source.replacen("state on = false", &format!("state on = {on}"), 1),
        );
        std::fs::write(app.join("app.forma"), &design).unwrap();
        let expected = readings(&app, &ids);
        std::fs::write(out.join(format!("nested-{on}.json")), expected.to_string()).unwrap();
        for development in [false, true] {
            build(
                &app,
                &out.join(format!("nested-{on}-{development}")),
                development,
            );
        }
    }

    let source = format!("component App\n  state on = false\n  state amount = 1\n  state zero = 0\n  action flip\n    on = !on\n  action refuse\n    on = !on\n    amount = amount / zero\n  view\n    column color=\"ink\"\n{FLIP}      button \"Refuse\" press=refuse testId=\"refuse\"\n      text `${{amount}}` testId=\"amount\"\n      column {PIN} gap=\"space\" testId=\"boundary\"\n        text \"Leaf\"\n");
    fixture(&app, &source);
    std::fs::write(
        app.join("app.forma"),
        design + "  ink = #112233 scheme=fixed\n    when density=roomy: #aabbcc\n",
    )
    .unwrap();
    for development in [false, true] {
        build(
            &app,
            &out.join(format!("refused-{development}")),
            development,
        );
    }

    let source = format!(
        "component App\n  state on = false\n  state quiet = false\n  action flip\n    on = !on\n  action edit(v: bool)\n    quiet = v\n  view\n    column\n{FLIP}      input type=\"checkbox\" checked=quiet input=edit aria-label=\"Quiet\"\n      column {PIN} gap=\"space\" testId=\"boundary\"\n        text \"Leaf\"\n"
    );
    assert_eq!(source.matches(PIN).count(), 1);
    for development in [false, true] {
        for dynamic in [false, true] {
            let source = if dynamic {
                source.clone()
            } else {
                source.replacen(PIN, "-exact-mode=\"density=compact\"", 1)
            };
            fixture(&app, &source);
            build(
                &app,
                &out.join(format!("bytes-{dynamic}-{development}")),
                development,
            );
        }
    }
}

#[test]
fn changing_modes_refuse_incompatible_binding_shapes_by_name() {
    let cases = [
        (
            "text_color",
            "ink",
            "\n      text \"ink\" color=\"ink\"",
            "dials\n  accent: color = inherit\n\ntheme\n  ink = accent\n    when density=roomy: #123456\n",
        ),
        (
            "tint_color",
            "ink",
            "\n      image \"symbol:add\" alt=\"Add\" -exact-tint-color=\"ink\"",
            "theme\n  ink = currentcolor\n    when density=roomy: #123456\n",
        ),
        (
            "height",
            "size",
            " height=\"size\"",
            "theme\n  size: length = 8px\n    when density=roomy: 100%\n",
        ),
        (
            "box_shadow",
            "shade",
            " box-shadow=\"shade\"",
            "theme\n  shade: box-shadow = 0 1px 3px #000000\n    when density=roomy: 0 1px 3px #000000, 0 2px 4px #111111\n",
        ),
        (
            "box_shadow",
            "shade",
            " box-shadow=\"shade\"",
            "theme\n  shade: box-shadow = 0 1px 3px #000000\n    when density=roomy: 0 1px 3px light-dark(#000000, #eeeeee)\n",
        ),
    ];
    let temp = tempfile::tempdir().unwrap();
    let app = temp.path().join("app");
    let mut failures = vec![];
    for (index, (property, token, binding, design)) in cases.iter().enumerate() {
        // Only window mode requires a single shadow shape across the axis.
        let source = if *property == "box_shadow" {
            format!("component App\n{WINDOW_PRESS}  view\n    column{binding}\n{FLIP}")
        } else {
            format!(
                "component App\n  state on = false\n  action flip\n    on = !on\n  view\n    column {PIN}{binding}\n{FLIP}"
            )
        };
        fixture(&app, &source);
        std::fs::write(
            app.join("app.forma"),
            format!("forma shapes\n\naxes\n  density = compact | roomy\n\n{design}"),
        )
        .unwrap();
        for development in [false, true] {
            let output = temp.path().join(format!("shape-{index}-{development}"));
            let result = exact_static_web::build(&exact_static_web::Build {
                app: app.clone(),
                out: output.clone(),
                development,
                fragment: None,
            });
            let messages: Vec<_> = result
                .findings
                .iter()
                .map(|finding| finding.message.as_str())
                .collect();
            let identifies = messages.iter().any(|message| match index {
                0 => {
                    message.contains(token)
                        && message.contains("mixes inherited and authored values")
                }
                1 => message.contains("currentcolor") && message.contains("no token can hold"),
                2 => message.contains("100%") && message.contains("not a percentage"),
                _ => message.contains(property) && message.contains(token),
            });
            if result.exit_code == 0 || !identifies || output.join("index.html").exists() {
                failures.push(format!(
                    "{index}/{development}: exit={} messages={messages:?}",
                    result.exit_code
                ));
            }
        }
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
}
