//! A slider's fill can start at a neutral value (LLP 1258.001 D1).

const PLAYER: &str = r#"component App:
  state speed = 1
  view:
    column:
      text `${speed}×`
      input type="range" min=0.5 max=2 step=0.25 bind=speed -exact-neutral-value=1 aria-label="Speed"
"#;

#[test]
fn only_apple_sliders_fill_from_a_neutral_value() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, PLAYER).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, PLAYER);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(host, "ios" | "macos") {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 6);
        assert!(refusal.message.contains("Remove `-exact-neutral-value`"));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn a_neutral_value_is_a_number_on_a_range() {
    for value in ["(speed / 2)", "\"1\"", "-0.5"] {
        contract::compile(&PLAYER.replace(
            "-exact-neutral-value=1",
            &format!("-exact-neutral-value={value}"),
        ))
        .unwrap();
    }
    for (from, to, named) in [
        (
            "-exact-neutral-value=1",
            "-exact-neutral-value=\"normal\"",
            "takes a number",
        ),
        (
            "-exact-neutral-value=1",
            "-exact-neutral-value=true",
            "-exact-neutral-value",
        ),
        (
            "-exact-neutral-value",
            "neutralValue",
            "-exact-neutral-value",
        ),
        (
            "`${speed}×`",
            "\"Speed\" -exact-neutral-value=1",
            "on an `input type=\"range\"`",
        ),
        // Plus and minus buttons have no fill.
        (
            "type=\"range\"",
            "type=\"range\" appearance=\"-exact-stepper\"",
            "on an `input type=\"range\"`",
        ),
    ] {
        let error = contract::compile(&PLAYER.replace(from, to))
            .unwrap_err()
            .to_string();
        assert!(error.contains(named), "{to}: {error}");
    }
}
