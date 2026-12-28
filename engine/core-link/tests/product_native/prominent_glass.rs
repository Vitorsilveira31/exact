#[test]
fn plan_uses_prominent_glass_follows_the_words_a_button_style_can_take() {
    for (style, uses) in [
        (r#""prominent-glass""#, true),
        (r#"(look == "a" ? "prominent-glass" : "filled")"#, true),
        (r#""glass""#, false),
        (r#"(look == "a" ? "glass" : "filled")"#, false),
    ] {
        let plan = contract::compile(&format!(
            r#"component App
  state look = "filled"
  action go:
    look = "a"
  view
    button "Go" appearance="auto" buttonStyle={style} press=go
"#
        ))
        .unwrap();
        assert_eq!(
            exact_core_link::plan_uses_prominent_glass(&plan),
            uses,
            "{style}"
        );
    }
}
