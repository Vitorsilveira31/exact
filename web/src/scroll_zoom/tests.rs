fn photo(more: &str) -> String {
    format!(
        r#"component App:
  view:
    column:
      scroll height=200 {more}:
        image "data:image/gif;base64,R0lGODlhAQABAAAAACw=" width="100%" height="100%" alt="Photo"
"#
    )
}

#[test]
fn only_a_page_with_a_zoom_brings_its_script() {
    let html = crate::expr_tests::build(&photo("-exact-max-zoom=4")).unwrap();
    assert!(html.contains(" data-exact-max-zoom=\"4\""), "{html}");
    assert!(html.contains("'gesturestart'"));
    // A page that never changes needs no watch for new boxes.
    assert!(!html.contains("MutationObserver"));
    let plain = crate::expr_tests::build(&photo("")).unwrap();
    assert!(!plain.contains("max-zoom") && !plain.contains("gesturestart"));
}

#[test]
fn an_embedded_module_stops_watching_when_it_ends() {
    let (_dir, mut request) = crate::regressions_tests::fixture(&photo("-exact-max-zoom=4"));
    request.development = false;
    let built = crate::build_embed(&request, &Default::default());
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let module = std::fs::read_to_string(request.out.join("index.js")).unwrap();
    let watch = module.find("new MutationObserver(find)").expect(&module);
    let end = "'abort',()=>{sizes.disconnect();boxes.disconnect();}";
    assert!(module[watch..].contains(end), "{module}");
}
