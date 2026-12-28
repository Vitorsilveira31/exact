const CARD: &str = r#"component App:
  state playing = false
  action togglePlayback:
    playing = !playing
  view:
    column:
      button "Play" press=togglePlayback -exact-accessibility-action="magic-tap"
"#;

#[test]
fn accessibility_actions_follow_the_host_on_source_and_saved_plans() {
    let path = std::path::Path::new("app.contract");
    for action in ["magic-tap", "escape"] {
        let source = CARD.replace("magic-tap", action);
        let (plan, _) = contract::compile_path_source_mapped(path, &source).unwrap();
        let mut session = contract::CompileSession::new();
        session.set_contract_overlay(path, source.as_str());
        for &host in contract::MODULE_TARGETS {
            let saved = contract::check_plan_target(&plan, host, None, path);
            let checked = session.check_target(path, Some(host), &mut Default::default());
            if host == "ios" || host == "macos" && action == "escape" {
                checked.unwrap();
                saved.unwrap();
            } else {
                let refusal = &checked.err().unwrap()[0];
                assert_eq!(refusal.span.line, 7);
                assert!(refusal.message.contains("-exact-accessibility-action"));
                assert!(refusal.message.contains("visible button"));
                assert_eq!(saved.unwrap_err()[0].message, refusal.message);
            }
        }
    }
}

#[test]
fn designate_only_a_button_with_a_press() {
    for (from, to, remedy) in [
        ("button", "text", "button"),
        (" press=togglePlayback", "", "press"),
        ("magic-tap", "play", "magic-tap"),
        ("\"magic-tap\"", "playing", "literal"),
    ] {
        let error = contract::compile(&CARD.replace(from, to))
            .unwrap_err()
            .to_string();
        assert!(
            error.contains("-exact-accessibility-action") && error.contains(remedy),
            "{error}"
        );
    }
}
