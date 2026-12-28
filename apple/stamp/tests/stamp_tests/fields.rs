use super::*;

#[test]
fn a_hidden_label_must_have_its_own_frame_at_every_call() {
    use exact_apple_stamp::classify::uikit_style_refusals;
    use exact_schema::NodeType;

    let mut plan = contract::compile(
        r#"component App:
  view:
    column:
      Reserved()
      view:
        Reserved()
component Reserved:
  view:
    text "Reserved" visibility="hidden"
"#,
    )
    .unwrap();
    assert_eq!(plan.component_uses.len(), 2);
    assert!(uikit_style_refusals(&plan).is_empty());
    let parent = plan.component_uses[1].parent.unwrap();
    plan.nodes.to_mut()[parent.0 as usize].node_type = NodeType::Text as u8;
    let nested = exact_plan::Plan::decode(&plan.encode()).unwrap();
    let refused = uikit_style_refusals(&nested);
    assert!(
        matches!(refused.as_slice(), [(_, "visibility")]),
        "{refused:?}"
    );
}

#[test]
fn seeded_unpresented_kinds_block_both_uikit_templates() {
    let app = TempDir::new().unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({"app":{"id":"org.example.reader","name":"Reader"}}),
    );
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let manifest = HostPackManifest::default_for(sdk);
        let request = ClassifyRequest {
            app_dir: app.path(),
            overrides: Default::default(),
            sdk,
            host_target: Target::LinuxX64,
            host_env: HostEnvironment::default(),
            development_host: Some(DevelopmentHost {
                manifest: &manifest,
                part_pin: None,
            }),
            keeps_secrets: false,
        };
        for (view, kind, name) in [
            (
                r#"iframe "data:text/html,Hello" sandbox="""#,
                "reader_unlinked",
                "iframe",
            ),
            (
                r#"input type="checkbox" aria-label="Agree""#,
                "uikit_kind_unsupported",
                "checkbox",
            ),
            (
                r#"column
      Panel(shown=false)
component Panel(shown: bool)
  view
    if shown:
      input type="checkbox" aria-label="Agree"
    else:
      text "Ready""#,
                "uikit_kind_unsupported",
                "checkbox",
            ),
        ] {
            fs::write(
                app.path().join("app.contract"),
                format!("component App:\n  view:\n    {view}\n"),
            )
            .unwrap();
            let result = classify(&request).unwrap();
            assert!(!result.stampable && !result.module_link, "{sdk:?} {view}");
            assert!(
                result
                    .native_reasons
                    .iter()
                    .any(|r| r.kind == kind && r.detail.contains(name)),
                "{:?}",
                result.native_reasons
            );
        }
    }
}

#[test]
fn uikit_text_fields_admit_only_a_literal_outline_reset() {
    for (node, accepted) in [
        (r#"textarea aria-label="Note" outline="none""#, true),
        (r#"input aria-label="Title" outline="none""#, true),
        (r#"textarea aria-label="Note" outline-style="none""#, true),
        (r#"input aria-label="Title" outline-style="none""#, true),
        (r#"textarea aria-label="Note" outline-style="solid""#, false),
        (r#"input aria-label="Title" outline="2px solid red""#, false),
        (r#"textarea aria-label="Note" outline-style=ring"#, false),
        (r#"input aria-label="Title" user-select="none""#, false),
        (r#"button "Save" outline="none""#, false),
    ] {
        let source = format!("component App:\n  state ring = \"none\"\n  view:\n    {node}\n");
        let plan = contract::compile(&source).unwrap();
        let core = exact_core_link::admit_ios(&plan, false);
        let product = exact_core_link::emit_uikit(&plan, false, false, true, false);
        let refused = exact_apple_stamp::classify::uikit_style_refusals(&plan);
        assert_eq!(core.is_ok(), accepted, "{node}: {core:?}");
        assert_eq!(product.is_ok(), accepted, "{node}: {:?}", product.err());
        assert_eq!(refused.is_empty(), accepted, "{node}: {refused:?}");
        if accepted {
            let android = exact_core_link::DYNAMIC
                .admit_on(
                    exact_core_plan::AdmissionHost::AndroidCanvas,
                    &plan,
                    |_, _| {},
                )
                .unwrap();
            assert_eq!(
                android.missing.get("value.style.outline_style"),
                Some(&1),
                "{node}"
            );
        }
    }
}

#[test]
fn url_results_need_a_host_that_can_reply() {
    let app = Path::new(env!("CARGO_MANIFEST_DIR")).join("../tool/tests/companion");
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let mut pack = HostPackManifest::default_for(sdk);
        let plan = classify_template(&app, sdk, &pack);
        assert!(plan.stampable, "{plan:?}");
        pack.hosts[0].url_results = false;
        let plan = classify_template(&app, sdk, &pack);
        assert!(!plan.stampable && !plan.module_link);
        assert!(plan
            .native_reasons
            .iter()
            .any(|r| r.kind == "url_results_unlinked"));
    }
}

#[test]
fn show_picker_needs_a_host_that_routes_the_command() {
    let app = TempDir::new().unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({"app":{"id":"org.example.pick","name":"Pick"}}),
    );
    fs::write(
        app.path().join("app.contract"),
        r#"component App:
  action pick:
    showPicker("file")
  view:
    column:
      button "Pick" press=pick
      input type="file" id="file" aria-label="File"
"#,
    )
    .unwrap();
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let current = HostPackManifest::default_for(sdk);
        let plan = classify_template(app.path(), sdk, &current);
        assert!(plan.stampable, "{plan:?}");
        let mut old = serde_json::to_value(current).unwrap();
        old["hosts"][0]
            .as_object_mut()
            .unwrap()
            .remove("show_picker");
        let plan = classify_template(app.path(), sdk, &serde_json::from_value(old).unwrap());
        assert!(!plan.stampable && !plan.module_link);
        assert!(plan
            .native_reasons
            .iter()
            .any(|r| r.kind == "show_picker_unlinked"));
    }
}

#[test]
fn scroll_features_require_a_capable_host_pack() {
    let app = TempDir::new().unwrap();
    write_hello_app(
        app.path(),
        serde_json::json!({"app":{"id":"org.example.scroll","name":"Scroll"}}),
    );
    let sdk = SdkTarget::Simulator;
    let current = HostPackManifest::default_for(sdk);
    let mut old = serde_json::to_value(&current).unwrap();
    old["hosts"][0]
        .as_object_mut()
        .unwrap()
        .remove("scroll_phase_and_flash");
    let old = serde_json::from_value(old).unwrap();
    for source in [
        r#"component App:
  action hint:
    flashScrollIndicators("card")
  view:
    scroll id="card" height=100:
      button "Hint" press=hint
"#,
        r#"type Port = { phase: string }
type Card = { scroll: Port? }
component App:
  resource card = exactGeometry("card") as shape Card
  view:
    scroll id="card" height=160:
      text (card.scroll?.phase ?? "none")
"#,
    ] {
        fs::write(app.path().join("app.contract"), source).unwrap();
        let plan = classify_template(app.path(), sdk, &current);
        assert!(plan.stampable, "{plan:?}");
        let plan = classify_template(app.path(), sdk, &old);
        assert!(
            !plan.stampable
                && !plan.module_link
                && plan
                    .native_reasons
                    .iter()
                    .any(|r| r.kind == "scroll_features_unlinked"),
            "{plan:?}"
        );
    }
}
