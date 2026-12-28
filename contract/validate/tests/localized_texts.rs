//! Stage 2 reads a text of an app with several languages as the compiler does.

use contract_validate::{validate_plan, BodyVerdict, PlanValidationReport};
use std::path::Path;

fn against(value: &str, compiled: &str) -> PlanValidationReport {
    let app = |value: &str| {
        format!(
            r#"component App:
  state page = 1
  state who = "Ada"
  derive question = {value}
  action next:
    page = page + 1
  view:
    button question press=next
"#
        )
    };
    let file = contract_syntax::parse(&app(value)).unwrap();
    let expanded = contract_syntax::expand(&file).unwrap();
    let entry = Path::new("tests/texts/app.contract");
    let plan = contract::compile_path_source(entry, &app(compiled)).unwrap();
    validate_plan(&file, &expanded, &plan)
}

#[test]
fn a_localized_text_compiles_to_what_the_source_says() {
    for value in [
        r#"t("name")"#,
        r#"page == 1 ? t("name") : page == 2 ? t("date") : t("name")"#,
        r#"t("greeting", n=page, who=who)"#,
    ] {
        against(value, value).require_all_validated().unwrap();
    }
}

#[test]
fn another_text_or_placeholder_is_a_mismatch() {
    for (value, compiled) in [
        (
            r#"page == 1 ? t("name") : t("date")"#,
            r#"page == 1 ? t("date") : t("name")"#,
        ),
        (
            r#"t("greeting", n=page, who=who)"#,
            r#"t("greeting", n=page + 1, who=who)"#,
        ),
    ] {
        assert_eq!(against(value, compiled).mismatches().len(), 1, "{value}");
    }
}

#[test]
fn a_text_that_a_count_chooses_is_left_undecided() {
    let value = r#"t("items", count=page)"#;
    let report = against(value, value);
    assert!(report.mismatches().is_empty(), "{report:?}");
    let undecided = |v: &BodyVerdict| matches!(v, BodyVerdict::Unknown { .. });
    assert!(report.verdicts.iter().any(undecided), "{report:?}");
}
