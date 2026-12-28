use super::*;

#[test]
fn empty_grants_add_no_native_requirement() {
    let app = TempDir::new().unwrap();
    let hello = fs::read(Path::new(APPS).join("hello/app.json")).unwrap();
    let mut meta: serde_json::Value = serde_json::from_slice(&hello).unwrap();
    meta["grants"] = serde_json::json!([]);
    write_hello_app(app.path(), meta);
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let plan = classify_template(app.path(), sdk, &HostPackManifest::default_for(sdk));
        assert!(plan.stampable && !plan.module_link, "{sdk:?} {plan:?}");
        assert!(plan.grants.is_empty());
    }
}

#[test]
fn stock_copy_requires_the_writer_and_only_its_grant() {
    let app = TempDir::new().unwrap();
    let root = app.path();
    for sdk in [SdkTarget::Device, SdkTarget::Simulator] {
        let current = HostPackManifest::default_for(sdk);
        let classify_copy = |manifest: &HostPackManifest, grants: &[&str]| {
            write_hello_app(
                root,
                serde_json::json!({"app":{"id":"org.example.copy","name":"Copy"},"grants":grants}),
            );
            fs::write(
                root.join("app.contract"),
                "component App:\n  action copy:\n    copyText(\"Diary\")\n  view:\n    button \"Copy\" press=copy\n",
            )
            .unwrap();
            classify_template(root, sdk, manifest)
        };
        let grant = &["clipboard.write"];
        let plan = classify_copy(&current, grant);
        assert!(plan.stampable && !plan.module_link, "{sdk:?} {plan:?}");
        assert_eq!(plan.grants, grant);
        // An empty package list declares nothing.
        let listed = r#"{"app":{"id":"org.example.copy","name":"Copy"},"grants":["clipboard.write"],"packages":[]}"#;
        fs::write(root.join("app.json"), listed).unwrap();
        assert!(classify_template(root, sdk, &current).stampable);
        let mut old = serde_json::to_value(&current).unwrap();
        old["hosts"][0]
            .as_object_mut()
            .unwrap()
            .remove("clipboard_writer");
        let mut other = current.clone();
        other.hosts[0].engine = "unknown".into();
        for (plan, kind) in [
            (
                classify_copy(&serde_json::from_value(old).unwrap(), grant),
                "clipboard_writer_unlinked",
            ),
            (classify_copy(&other, grant), "clipboard_writer_unlinked"),
            (classify_copy(&current, &[]), "clipboard_writer_invalid"),
            (
                classify_copy(&current, &["clipboard.write", "camera"]),
                "manifest_native_binary",
            ),
        ] {
            assert!(
                !plan.stampable && plan.native_reasons.iter().any(|r| r.kind == kind),
                "{sdk:?} {kind} {plan:?}"
            );
        }
        let modules = root.join("modules");
        fs::create_dir(&modules).unwrap();
        fs::write(modules.join("Extra.swift"), "").unwrap();
        let plan = classify_copy(&current, grant);
        assert!(
            !plan.stampable
                && plan
                    .native_reasons
                    .iter()
                    .any(|r| r.kind == "native_module_dir")
        );
        fs::remove_dir_all(modules).unwrap();
    }
}

#[test]
fn a_text_writer_alone_cannot_stamp_a_chart() {
    let app = TempDir::new().unwrap();
    let root = app.path();
    write_hello_app(
        root,
        serde_json::json!({"app":{"id":"org.example.chart","name":"Chart"},"grants":["clipboard.write"]}),
    );
    fs::write(
        root.join("app.contract"),
        r##"component App:
  action copy:
    copyImage("#chart")
  view:
    button "Copy" id="chart" press=copy
"##,
    )
    .unwrap();
    for sdk in [SdkTarget::Simulator, SdkTarget::Device] {
        let manifest = HostPackManifest::default_for(sdk);
        let plan = classify_template(root, sdk, &manifest);
        assert!(plan.stampable && !plan.module_link, "{sdk:?} {plan:?}");
        let mut old = serde_json::to_value(manifest).unwrap();
        old["hosts"][0]
            .as_object_mut()
            .unwrap()
            .remove("clipboard_pictures");
        let plan = classify_template(root, sdk, &serde_json::from_value(old).unwrap());
        assert!(
            !plan.stampable
                && !plan.module_link
                && plan
                    .native_reasons
                    .iter()
                    .any(|r| r.detail.contains("copyImage")),
            "{sdk:?} {plan:?}"
        );
    }
}
