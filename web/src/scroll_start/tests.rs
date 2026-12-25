fn chart(policy: &str) -> String {
    format!(
        r#"component App:
  state count = 4
  action add:
    count = count + 1
  view:
    column:
      button "Add" press=add
      scroll overflow-x="scroll" overflow-y="hidden" {policy} width=200 height=80:
        view width=600:
          text count.toString()
"#
    )
}

#[test]
fn a_scroll_that_opens_at_its_end_brings_the_script() {
    let html = crate::expr_tests::build(&chart(r#"scroll-start="end""#)).unwrap();
    assert!(html.contains(" data-exact-scroll-start=\"\""), "{html}");
    assert!(html.contains("new ResizeObserver(open)"));
    assert!(html.contains("new MutationObserver(find)"));

    // A page that never changes needs no watch for new boxes.
    let fixed = chart(r#"scroll-start="end""#)
        .replace("      button \"Add\" press=add\n", "")
        .replace("  action add:\n    count = count + 1\n", "");
    let html = crate::expr_tests::build(&fixed).unwrap();
    assert!(html.contains("new ResizeObserver(open)") && !html.contains("MutationObserver"));

    // The default, written out, costs nothing.
    let plain = crate::expr_tests::build(&chart("")).unwrap();
    assert!(!plain.contains("scroll-start") && !plain.contains("ResizeObserver"));
    let written = crate::expr_tests::build(&chart(r#"scroll-start="start""#)).unwrap();
    assert_eq!(written, plain);
}

#[test]
fn an_embedded_module_stops_watching_when_it_ends() {
    let (_dir, mut request) = crate::regressions_tests::fixture(&chart(r#"scroll-start="end""#));
    request.development = false;
    let built = crate::build_embed(&request, &Default::default());
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    let module = std::fs::read_to_string(request.out.join("index.js")).unwrap();
    let watch = module.find("new MutationObserver(find)").expect(&module);
    let end = "'abort',()=>{sizes.disconnect();boxes.disconnect();}";
    assert!(module[watch..].contains(end), "{module}");
    assert!(module.find("routeEmbedAc=").is_some_and(|at| at < watch));
}
