use super::*;

pub(super) fn publish_data_browser_fixtures(root: &Path, development: bool) {
    let draft = r#"component Form
  state draft = "initial"
  state count = 0
  action edit(value: string)
    draft = value
    count = count + 1
  action submit
    count = count + 1
  view
    column DATA_ATTRIBUTE
      input value=draft input=edit submit=submit aria-label="Draft" testId="field"
      text `${count}` testId="visible"
"#;
    let fixtures = [
        (
            "aggregate",
            vec!["first", "second"],
            false,
            AGGREGATE.into(),
        ),
        (
            "snapshot-constant",
            vec!["fixed"],
            true,
            SNAPSHOT_CONSTANT.into(),
        ),
        (
            "snapshot-constant-seeded",
            vec!["fixed"],
            true,
            SNAPSHOT_CONSTANT
                .replace("name = name +", "name = copy +")
                .replace("    copy = name\n", ""),
        ),
        ("aggregate-single", vec!["value"], false, AGGREGATE_BOUNDARY.into()),
        (
            "aggregate-many",
            vec!["empty", "fixed", "mode", "value", "missing"],
            false,
            AGGREGATE_BOUNDARY.replace("data-value=draft", r#"--n=42 data-empty="" data-fixed="quote \"\" slash \\ line\n" data-mode=false data-missing=none data-value=draft"#),
        ),
        ("projected-record", vec!["name"], false, CONSTRUCTED_RECORD.into()),
        ("projected-record-cold", vec!["name"], false, CONSTRUCTED_RECORD.replace(
            "state slug = \"displayed\"",
            "state slug = \"updated\"",
        )),
        ("window-input", vec!["count"], false, WINDOW_DRAFT.into()),
        (
            "plain-window-input",
            vec![],
            false,
            WINDOW_DRAFT.replace(" data-count=count", ""),
        ),
        (
            "input",
            vec!["count"],
            false,
            draft.replace(" DATA_ATTRIBUTE", " data-count=count"),
        ),
        (
            "plain-input",
            vec![],
            false,
            draft.replace(" DATA_ATTRIBUTE", ""),
        ),
    ];
    #[path = "../support/core_engine.rs"]
    mod core_engine;
    use core_engine::{TestEvent as Event, TestRunner as Runner};

    let plan = contract::compile(SNAPSHOT_CONSTANT).unwrap();
    let mut runner = Runner::boot(plan, (), Default::default(), "/").unwrap();
    let button = runner
        .kernel()
        .node_by_key(runner.kernel().find_by_test_id("change")[0])
        .unwrap()
        .id;
    let reading = |runner: &Runner<()>| {
        let pane = runner.kernel().find_by_test_id("pane")[0];
        let node = runner.kernel().node_by_key(pane).unwrap();
        let attrs: serde_json::Value =
            serde_json::from_str(node.props.str(exact_kernel_style::PropId::Dataset).unwrap())
                .unwrap();
        (
            node.props
                .str(exact_kernel_style::PropId::Text)
                .unwrap()
                .to_owned(),
            attrs["fixed"].as_str().unwrap().to_owned(),
        )
    };
    let mut presses = vec![reading(&runner)];
    for _ in 0..2 {
        runner.dispatch(button, Event::Press).unwrap();
        presses.push(reading(&runner));
    }
    assert_eq!(presses[1], ("a!".into(), "baked".into()));
    std::fs::write(
        root.join("snapshot-presses.json"),
        serde_json::to_vec(&presses).unwrap(),
    )
    .unwrap();

    use exact_core_eval::native_props::serialize as native_props;
    use exact_plan::Value;

    let one = [Value::str("value"), Value::str("")];
    let many = [
        Value::str("--n"),
        Value::Number(42.0),
        Value::str("empty"),
        Value::str(""),
        Value::str("fixed"),
        Value::str("quote \"\" slash \\ line\n"),
        Value::str("mode"),
        Value::Bool(false),
        Value::str("missing"),
        Value::Option(None),
        Value::str("value"),
        Value::str(""),
    ];
    let budgets = serde_json::json!({
        "limit": exact_plan::bytecode::MAX_STRING,
        "aggregate-single": native_props(&one).unwrap().len(),
        "aggregate-many": native_props(&many).unwrap().len(),
    });
    std::fs::write(root.join("dataset-budgets.json"), budgets.to_string()).unwrap();

    for (name, words, snapshot, source) in fixtures {
        let request = prepare(
            &root.join(format!("{name}-{development}")),
            &data_manifest(&words, snapshot),
            &source,
            development,
        );
        let result = build(&request);
        assert_eq!(
            result.exit_code, 0,
            "{name}, development={development}: {:?}",
            result.findings
        );
        if name.ends_with("window-input") {
            let html = std::fs::read_to_string(request.out.join("index.html")).unwrap();
            // The control writer owns the windowed field, and no second writer is beside it.
            assert!(
                html.contains("function controlPublish(") && !html.contains("windowDraft"),
                "{name}: windowed input writer"
            );
        }
    }
}
