use super::*;

#[test]
fn date_picker_admits_a_controlled_time_and_refuses_canvas() {
    let source = r#"component App:
  state meal = "12:30"
  action choose(v: string):
    meal = v
  view:
    main:
      input type="time" value=meal input=choose change=choose aria-label="Meal time"
"#;
    let (dir, plan) = compile_ios_plan(source);
    admit_ios_plan(&plan, dir.path(), false).unwrap();
    check_ios_plan(&plan, dir.path(), false, false).unwrap();

    let (_, canvas) = compile_ios_plan(&format!(
        "{source}      canvas surface=rectangle(20,\"#14954a\") width=40 height=32\n"
    ));
    let drawers = crate::root().join("apple/tool/tests/canvas/resident");
    let refusals = admit_ios_plan(&canvas, &drawers, false).unwrap_err();
    assert_eq!(
        refusals[0].key.as_deref(),
        Some("host.ios.unpresented-control.time")
    );
    assert_eq!(refusals[0].nodes, [NodesId(1)]);
    assert!(inspect_scene(&canvas, true, false)
        .refusals
        .iter()
        .any(|r| r.message.contains("time")));
}

#[test]
fn date_picker_rejects_unsupported_clock_precision_and_overnight_bounds() {
    for attrs in [r#"value="10:20:30""#, r#"min="20:00" max="06:00""#] {
        let source = format!(
            "component App:\n  view:\n    input type=\"time\" {attrs} aria-label=\"Time\"\n"
        );
        let (dir, plan) = compile_ios_plan(&source);
        let refusals = admit_ios_plan(&plan, dir.path(), false).unwrap_err();
        assert!(refusals
            .iter()
            .any(|r| r.key.as_deref() == Some("host.ios.time-precision")));
    }
}

#[test]
fn pickers_take_steps_that_divide_the_hour_and_refuse_the_others() {
    for (kind, attrs, key) in [
        ("time", r#"min="08:00" step="900""#, None),
        ("time", r#"min="08:10" max="17:50" step="600""#, None),
        ("time", r#"step="60""#, None),
        (
            "datetime-local",
            r#"min="2027-01-08T23:30" step="1800""#,
            None,
        ),
        ("date", r#"min="2026-12-07""#, None),
        ("date", r#"step="1""#, None),
        ("date", r#"min="2026-12-07" step="7""#, None),
        ("date", r#"step="3""#, None),
        ("date", r#"step="16777217""#, Some("date-step")),
        ("date", r#"step=gap"#, Some("date-step")),
        ("time", r#"step="30""#, Some("time-step")),
        ("time", r#"step="420""#, Some("time-step")),
        ("time", r#"step="3600""#, Some("time-step")),
        ("time", r#"min="08:07" step="900""#, Some("time-step")),
        ("time", r#"step=gap"#, Some("time-step")),
        (
            "datetime-local",
            r#"min=from step="900""#,
            Some("time-step"),
        ),
    ] {
        let (dir, plan) = compile_ios_plan(&format!(
            "component App:\n  state gap = \"900\"\n  state from = \"2027-01-08T23:30\"\n  action move:\n    gap = \"60\"\n    from = \"\"\n  view:\n    column:\n      input type=\"{kind}\" {attrs} aria-label=\"At\"\n      button \"Move\" press=move\n"
        ));
        let refusals = admit_ios_plan(&plan, dir.path(), false)
            .err()
            .unwrap_or_default();
        let keys: Vec<_> = refusals.iter().filter_map(|r| r.key.as_deref()).collect();
        let expected = key.map(|key| format!("host.ios.{key}"));
        assert_eq!(keys, Vec::from_iter(&expected), "{kind} {attrs}");
        let step = refusals.iter().flat_map(|r| r.sites()).all(|site| {
            matches!(site, AdmissionSite::NodeBinding(_, id) if plan.binding(id).is_prop(PropId::Step))
        });
        assert!(step, "{kind} {attrs}");
    }
}

#[test]
fn date_time_picker_admits_an_overnight_interval_and_refuses_what_it_would_ignore() {
    let admits = |attrs: &str| {
        let (dir, plan) = compile_ios_plan(&format!(
            "component App:\n  state at = \"\"\n  state from = \"2027-01-08T23:30\"\n  action move:\n    from = \"\"\n  view:\n    column:\n      input type=\"datetime-local\" {attrs} aria-label=\"Reminder\"\n      button \"Move\" press=move\n"
        ));
        assert!(crate::selection::date_picker(&plan, false, false));
        match admit_ios_plan(&plan, dir.path(), false) {
            Ok(_) => true,
            Err(refusals) => {
                assert_eq!(refusals.len(), 1, "{refusals:?}");
                let key = refusals[0].key.as_deref();
                assert_eq!(key, Some("host.ios.time-precision"), "{attrs}");
                false
            }
        }
    };
    for attrs in [
        r#"min="2027-01-08T23:30" max="2027-01-09T01:00" bind=at"#,
        r#"min=from max="2027-01-09T01:00" bind=at"#,
        r#"value="""#,
    ] {
        assert!(admits(attrs), "{attrs}");
    }
    for attrs in [
        r#"min="2027-02-29T10:00" bind=at"#,
        r#"max="2027-01-08 23:30" bind=at"#,
        r#"value="2027-01-08T23:30:15""#,
        r#"min="2027-01-09T01:00" max="2027-01-09T00:30" bind=at"#,
    ] {
        assert!(!admits(attrs), "{attrs}");
    }
}

#[test]
fn date_picker_admits_a_controlled_date_and_refuses_canvas() {
    let source = r#"component App:
  state day = "2024-02-29"
  action choose(v: string):
    day = v
  view:
    main:
      input type="date" value=day input=choose change=choose aria-label="Sample date"
"#;
    let (dir, plan) = compile_ios_plan(source);
    admit_ios_plan(&plan, dir.path(), false).unwrap();
    check_ios_plan(&plan, dir.path(), false, false).unwrap();

    let (_, canvas) = compile_ios_plan(&format!(
        "{source}      canvas surface=rectangle(20,\"#14954a\") width=40 height=32\n"
    ));
    let drawers = crate::root().join("apple/tool/tests/canvas/resident");
    let refusals = admit_ios_plan(&canvas, &drawers, false).unwrap_err();
    assert_eq!(
        refusals[0].key.as_deref(),
        Some("host.ios.unpresented-control.date")
    );
    assert_eq!(refusals[0].nodes, [NodesId(1)]);
    assert!(inspect_scene(&canvas, true, false)
        .refusals
        .iter()
        .any(|r| r.message.contains("date")));
}
