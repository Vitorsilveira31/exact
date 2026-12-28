use super::*;

const PAIRS: &str = "catches.filter(c => catches.filter(d => d.boat == c.boat).length > 1)";

/// The warnings of two passing tests whose replies each take `derive` or `view` past the limit
/// of one evaluation.
fn warnings(derive: &str, view: &str) -> Vec<String> {
    let app = format!(
        r#"type Catch = {{ id: string, boat: string }}

source loadCatches() -> Catch[]:
  url "https://api.example.com/catches"

component App:
  resource catches = loadCatches() as shape Catch[] else empty()
  derive twins = {derive}
  action again():
    refresh catches
  view:
    column:
      text `${{twins.length}} twins` testId="twins"
      button "Again" press=again testId="again"
{view}
"#
    );
    let rows = (0..300).map(|i| format!(r#"{{"id":"c{i}","boat":"Boat {}"}}"#, i % 9));
    let rows = Vec::from_iter(rows).join(",");
    let test = |name: &str| {
        format!("test \"{name}\":\n  clock data\n  tap \"again\"\n  expect text \"twins\" == \"0 twins\"\n")
    };
    let tests = format!(
        "answer fetch \"https://api.example.com/catches\" with 200 [{rows}]\n\n{}\n{}",
        test("first"),
        test("second")
    );
    let outcome = run_fixture(&app, &tests);
    let failed = failures(&outcome);
    assert!(
        failed.len() == 2 && failed.iter().all(|(_, why)| why.is_empty()),
        "{failed:?}"
    );
    let warned = outcome.findings.into_iter().map(|finding| {
        assert_eq!(finding.severity, exact_diag::Severity::Warning);
        finding.message
    });
    warned.collect()
}

#[test]
fn a_reply_that_passes_the_step_limit_warns_once_with_the_value_and_its_line() {
    let list = format!("      for c in {PAIRS} key=c.id:\n        text c.boat");
    for (derive, view, place) in [
        (PAIRS, "", "app.contract:8:3"),
        ("catches.slice(0, 0)", &list, "app.contract:15:7"),
    ] {
        let warned = warnings(derive, view);
        let [warning] = &warned[..] else {
            panic!("{warned:?}");
        };
        assert!(
            warning.starts_with("first: ")
                && warning.contains("65,536 list steps")
                && warning.contains(place),
            "{warning}"
        );
        assert_eq!(
            warning.contains("derive `twins`"),
            derive == PAIRS,
            "{warning}"
        );
    }
}

#[test]
fn a_reply_within_the_step_limit_warns_of_nothing() {
    assert_eq!(warnings("catches.slice(0, 0)", ""), Vec::<String>::new());
}
