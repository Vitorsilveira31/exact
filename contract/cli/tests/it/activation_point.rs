//! Where VoiceOver's touch starts in an element (LLP 1172.015 E3).

const RECORDING: &str = r#"component App:
  state progress = 80
  action play:
    progress = 0
  view:
    column role="button" aria-label="Recording" press=play -exact-accessibility-activation-point=`${progress}% 50%`:
      text "Waveform"
"#;

#[test]
fn only_ios_places_the_touch_of_a_screen_reader() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, RECORDING).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, RECORDING);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if host == "ios" {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 6);
        assert!(refusal.message.ends_with("or use it in an iOS entry."));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn the_point_has_the_form_of_a_transform_origin() {
    let computed = "`${progress}% 50%`";
    for point in [
        "\"right 8px\"",
        "\"0 -2.5px\"",
        "\"top left\"",
        "\"bottom\"",
        "(progress > 0 ? \"80% 50%\" : \"center\")",
    ] {
        contract::compile(&RECORDING.replace(computed, point)).unwrap();
    }
    for (from, to, named) in [
        (computed, "\"0.8, 0.5\"", "such as \"80% 50%\""),
        (computed, "\"80 50\"", "is not a point"),
        (computed, "\"8px left\"", "is not a point"),
        (computed, "\"left right\"", "is not a point"),
        (computed, "\"1px 2px 0\"", "is not a point"),
        (
            computed,
            "(progress > 0 ? \"80% 50%\" : \"middle\")",
            "=\"middle\"` is not a point",
        ),
        (computed, "0.8", "string"),
        (
            "-exact-accessibility-activation-point",
            "accessibilityActivationPoint",
            "-exact-accessibility-activation-point",
        ),
    ] {
        let error = contract::compile(&RECORDING.replace(from, to))
            .unwrap_err()
            .to_string();
        assert!(error.contains(named), "{to}: {error}");
    }
}
