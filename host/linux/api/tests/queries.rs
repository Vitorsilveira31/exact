//! A query presenter without the `context-menus` feature refuses an app that opens one.
#![cfg(all(feature = "queries", not(feature = "context-menus")))]

#[test]
fn seeded_a_query_presenter_without_context_menus_names_the_feature() {
    let root = tempfile::tempdir().unwrap();
    let manifest = r#"{"app":{"id":"org.example.live","name":"Test"}}"#;
    std::fs::write(root.path().join("app.json"), manifest).unwrap();
    let file = root.path().join("app.contract");
    let check = |event: &str| {
        let source = format!(
            r#"component App:
  state n = 1
  resource result = twice(n) as shape number
  action add:
    n = n + 1
  view:
    button result.toString() {event}=add
"#
        );
        std::fs::write(&file, source).unwrap();
        let plan = contract::compile_path(&file).unwrap();
        exact_linux_api::live::describe(root.path(), &plan, false, "sample").map(drop)
    };
    check("press").unwrap();
    let refused = check("contextmenu").unwrap_err();
    assert_eq!(refused, exact_linux_api::CONTEXT_REPAIR);
}
