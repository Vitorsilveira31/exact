fn page(text: &str) -> String {
    let source = format!(
        r#"component App:
  state words = "One"
  action change:
    words = "Two"
  view:
    column:
      button "Change" press=change
      text words {text}
"#
    );
    crate::expr_tests::build(&source).unwrap()
}

#[test]
fn only_a_text_that_wraps_brings_the_script() {
    let wrapped = page(r#"line-clamp=2 text-fit="shrink 50%""#);
    assert!(wrapped.contains(" data-exact-text-fit=\"\""), "{wrapped}");
    assert!(wrapped.contains("--exact-text-fit:50"), "{wrapped}");
    assert!(wrapped.contains("new MutationObserver(change)"));

    for other in [
        r#"white-space="nowrap" text-fit="shrink 50%""#,
        r#"line-clamp=2 text-fit="none""#,
        r#"line-clamp=2 text-fit="NONE""#,
        r#"line-clamp=2 text-fit="shrink 100%""#,
        "line-clamp=2",
    ] {
        let html = page(other);
        assert!(!html.contains("exact-text-fit"), "{other}: {html}");
        assert!(!html.contains("ResizeObserver"), "{other}: {html}");
    }
}

#[test]
fn an_embedded_module_stops_watching_when_it_ends() {
    let source = "component App:\n  view:\n    text \"One\" line-clamp=2 text-fit=\"shrink 50%\"\n";
    let (_dir, mut request) = crate::regressions_tests::fixture(source);
    request.development = false;
    let built = crate::build_embed(&request, &Default::default());
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let module = std::fs::read_to_string(request.out.join("index.js")).unwrap();
    let watch = module.find("new MutationObserver(change)").expect(&module);
    let end = format!("'abort',()=>{{{}}}", super::SCRIPT.ended);
    assert!(module[watch..].contains(&end), "{module}");
}
