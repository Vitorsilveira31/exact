//! A range drawn as a stepper (LLP 1258.001 D1).

const DECK: &str = r#"component App:
  state perDay = 10
  view:
    row:
      text `New cards per day: ${perDay}`
      input type="range" appearance="-exact-stepper" min=5 max=30 step=5 bind=perDay aria-label="New cards per day" testId="perDay"
"#;

#[test]
fn only_apple_hosts_draw_a_range_as_a_stepper() {
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, DECK).unwrap();
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        if matches!(host, "ios" | "macos") {
            built.unwrap();
            saved.unwrap();
            continue;
        }
        let refusal = &built.unwrap_err()[0];
        assert_eq!(refusal.span.line, 6);
        assert!(refusal
            .message
            .contains("Remove `appearance=\"-exact-stepper\"` to show a slider"));
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
    }
}

/// A slider fills its row. A stepper has the platform's size.
#[test]
fn a_stepper_keeps_its_own_width() {
    let width = |source: &str| {
        let plan = contract::compile(source).unwrap();
        let bound = plan.bindings.iter().any(|b| {
            b.kind == exact_plan::BindingKind::Style
                && b.id == exact_kernel_style::StyleId::Width as u16
        });
        bound
    };
    assert!(!width(DECK));
    assert!(width(&DECK.replace(" appearance=\"-exact-stepper\"", "")));
}

/// The host reads the bounds from the scene, the implicit ones too.
#[test]
fn a_stepper_without_bounds_still_publishes_them() {
    let bare = DECK.replace("min=5 max=30 step=5 bind=perDay ", "");
    let plan = contract::compile(&bare).unwrap();
    assert!(exact_core_plan::needs_columns(&plan));
    let text = "component App:\n  view:\n    text \"Deck\"\n";
    assert!(!exact_core_plan::needs_columns(
        &contract::compile(text).unwrap()
    ));
}

#[test]
fn a_stepper_needs_a_range() {
    let text = DECK.replace("text `", "text appearance=\"-exact-stepper\" `");
    let error = contract::compile(&text).unwrap_err().to_string();
    assert!(
        error.contains("is for an `input type=\"range\"`"),
        "{error}"
    );
}

#[test]
fn only_ios_draws_a_thumbless_slider() {
    let path = std::path::Path::new("app.contract");
    let source = DECK.replace("-exact-stepper", "-exact-thumbless");
    let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source.as_str());
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if host == "ios" {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
        } else {
            let refusal = &checked.err().unwrap()[0];
            assert_eq!(refusal.span.line, 6);
            assert!(refusal.message.contains("`-exact-thumbless`"));
            assert!(refusal
                .message
                .contains("Remove `appearance` from this range"));
            assert_eq!(built.unwrap_err()[0].message, refusal.message);
            assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        }
    }
    let bad = source.replace(
        "\"-exact-thumbless\"",
        "(perDay > 5 ? \"-exact-thumbless\" : \"slim\")",
    );
    let error = contract::compile(&bad).unwrap_err().to_string();
    assert!(
        error.contains("-exact-thumbless") && error.contains("auto"),
        "{error}"
    );
}

#[test]
fn a_thumbless_slider_needs_a_range() {
    for (tag, appearance) in [
        ("text", r#""-exact-thumbless""#),
        ("button", r#""-exact-thumbless""#),
        (
            "text",
            r#"((compact ? some("-exact-thumbless") : none) ?? "auto")"#,
        ),
    ] {
        let bad = format!(
            "component App:\n  state compact = true\n  view:\n    {tag} \"Level\" appearance={appearance}\n"
        );
        let error = contract::compile(&bad).unwrap_err().to_string();
        assert!(
            error.contains("-exact-thumbless") && error.contains("input type=\"range\""),
            "{error}"
        );
    }
}

#[test]
fn a_slider_takes_its_appearance_from_a_component_prop() {
    let choice = r#"(compact ? "-exact-thumbless" : "auto")"#;
    let ty = r#"enum<"-exact-thumbless", "auto">"#;
    for (prop, argument, appearance, hidden) in [
        (ty, choice, "look", true),
        (
            "string?",
            r#"(compact ? some("-exact-thumbless") : none)"#,
            r#"(look ?? "auto")"#,
            true,
        ),
        (ty, choice, r#"(look == "auto" ? "auto" : look)"#, true),
        (
            "string?",
            r#"some("-exact-thumbless")"#,
            r#"(look ?? "auto")"#,
            true,
        ),
        ("string?", "none", r#"(look ?? "-exact-thumbless")"#, true),
        (
            "string?",
            r#"some("auto")"#,
            r#"(look ?? "-exact-thumbless")"#,
            false,
        ),
    ] {
        let source = format!(
            r#"component App:
  state compact = true
  view:
    Seek(look={argument})
component Seek(look: {prop}):
  view:
    input type="range" appearance={appearance} aria-label="Playback"
"#
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(exact_core_plan::slider_thumbless(&plan), hidden, "{source}");
        assert!(!plan.bindings.iter().any(|b| {
            b.kind == exact_plan::BindingKind::Style
                && b.id == exact_kernel_style::StyleId::Appearance as u16
        }));
    }
}

#[test]
fn a_slider_checks_the_supplied_appearance_against_its_fallback() {
    for argument in [r#"some("none")"#, r#"(compact ? some("none") : none)"#] {
        let source = format!(
            r#"component App:
  state compact = true
  view:
    Seek(look={argument})
component Seek(look: string?):
  view:
    input type="range" appearance=(look ?? "-exact-thumbless") aria-label="Playback"
"#
        );
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(
            error.contains("Choose between")
                && error.contains("-exact-thumbless")
                && error.contains("auto"),
            "{error}"
        );
    }
}

#[test]
fn a_slider_reads_two_shared_props() {
    let source = r#"component App:
  state compact = true
  view:
    Seek(flag=(!compact), look=(compact ? "-exact-thumbless" : "auto"))
component Seek(flag: bool, look: string):
  view:
    input type="range" appearance=(flag ? (look == "auto" ? "auto" : look) : (flag ? look : "auto")) aria-label="Playback"
"#;
    let plan = contract::compile(source).unwrap();
    assert!(exact_core_plan::slider_thumbless(&plan));
}
