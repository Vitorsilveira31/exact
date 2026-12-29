use super::*;

#[test]
fn a_signed_update_needs_row_toggle_reporting() {
    let source = include_str!("../../tests/delivery/search.contract");
    let before = contract::compile(source).unwrap();
    let after =
        contract::compile(&source.replace("delete=go", "delete=go toggle=changed")).unwrap();
    let needed = ios_needs(&after);
    let refused = stage(&ios_needs(&before), &after, needed.clone());
    assert!(refused.contains("swipe_toggles"), "{refused}");
    assert_eq!(stage(&needed, &after, needed.clone()), "staged");
    let legacy = signed::Fixture::new().manifest(&[]);
    let reason = check_ios_update(Some(&before), &after, &legacy).unwrap_err();
    assert!(reason.contains("handlers.swipe-toggle"), "{reason}");
    check_ios_update(Some(&after), &after, &legacy).unwrap();
}

#[test]
fn only_a_binary_with_a_store_can_stage_a_secret_call() {
    use crate::build::{core_product::Own, prebuilt_reader_tests::Linked};
    let dir = tempfile::tempdir().unwrap();
    let app = dir.path();
    fs::write(
        app.join("app.json"),
        r#"{"app":{"id":"org.example.notes","name":"Notes"}}"#,
    )
    .unwrap();
    let source = app.join("app.contract");
    fs::write(&source, "component App:\n  view:\n    text \"Ready\"\n").unwrap();
    let plan = contract::compile_path(&source).unwrap();
    let script = exact_js_ibex_compile::compile_module(
        "app.ts",
        "export function label() { return 'Ready' }",
    )
    .unwrap();
    let linked = |bytes: &[u8], delivery| {
        fs::write(app.join("app.ibc"), bytes).unwrap();
        let build = Linked::of(
            BuildAction::LinkOwn(Own::Core),
            Options::release(true),
            &source,
            &Default::default(),
        )
        .unwrap();
        let out = build.out.path();
        for file in ["Links.swift", "Links.h"] {
            let links = fs::read_to_string(out.join(file)).unwrap();
            assert_eq!(
                links.contains("exact_ibex_update_loads("),
                delivery,
                "{file}"
            );
        }
        fs::read(out.join("Notes.app/delivery.json"))
            .ok()
            .map(|boot| {
                serde_json::from_slice::<exact_delivery::DeliveryBootstrap>(&boot)
                    .unwrap()
                    .linked_capabilities
            })
    };
    assert!(linked(&script.bytes, false).is_none());
    fs::write(
        app.join("delivery.json"),
        bootstrap(&signed_root()).to_string(),
    )
    .unwrap();
    let plain = linked(&script.bytes, true).unwrap();
    let kept = script.with_secret_grants(&["secret.keep example".into()]);
    let needed = linked(&kept.bytes, true).unwrap();
    let reason = stage(&plain, &plan, needed.clone());
    assert!(reason.contains("exact:secrets"), "{reason}");
    assert_eq!(stage(&needed, &plan, needed.clone()), "staged");
}
