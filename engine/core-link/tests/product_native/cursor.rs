#[test]
fn only_appkit_links_a_cursor_or_font_smoothing() {
    for view in [
        "box cursor=shape",
        r#"box cursor=(shape == "grab" ? "pointer" : "auto")"#,
        "for word in words key=word:\n        box cursor=word",
        r#"box -webkit-font-smoothing="antialiased""#,
        r#"box -webkit-font-smoothing=(shape == "grab" ? "antialiased" : "auto")"#,
    ] {
        let source = format!(
            r#"component App:
  state shape = "grab"
  state words = ["text", "move"]
  view:
    column:
      {view}
"#
        );
        let plan = contract::compile(&source).unwrap();
        let appkit = exact_core_link::emit_appkit(&plan, false, false, true, false).unwrap();
        assert!(appkit.contains("paint: Some("), "{view}: {appkit}");
        // The other hosts keep their pointer and their strokes. They take the app and link nothing.
        let uikit = |p| exact_core_link::emit_uikit(p, false, false, true, false).unwrap();
        for emit in [
            uikit,
            |p| exact_core_link::emit_android(p).unwrap(),
            |p| exact_core_link::emit(p).unwrap(),
        ] {
            let links: String = emit(&plan);
            assert!(!links.contains("PaintOp"), "{view}: {links}");
            assert!(!links.contains("paint: Some("), "{view}: {links}");
        }
    }
}
