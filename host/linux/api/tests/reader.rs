//! A presenter without the `reader` feature refuses an app with an `iframe`.
#![cfg(not(feature = "reader"))]

#[test]
fn seeded_a_presenter_without_pages_names_the_feature() {
    let root = tempfile::tempdir().unwrap();
    let check = |view: &str| {
        let plan = contract::compile(&format!("component App:\n  view:\n    {view}\n")).unwrap();
        exact_linux_api::describe(root.path(), &plan, false).map(drop)
    };
    check(r#"text "Hello""#).unwrap();
    for source in ["data:text/html,Hello", "https://example.invalid/"] {
        let refused = check(&format!(r#"iframe "{source}" sandbox="" height=200"#));
        assert_eq!(refused.unwrap_err(), exact_linux_api::READER_REPAIR);
    }
}
