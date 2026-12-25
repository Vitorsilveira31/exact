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
