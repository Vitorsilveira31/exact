use super::*;

/// A year of rows, longer than 64 KiB.
fn year() -> String {
    let rows = (0..2400).map(|i| {
        let boat = i % 9;
        format!(r#"{{"id":"catch-{i:05}","boat":"Boat {boat}","species":"Mackerel","kg":2}}"#)
    });
    let rows = format!("[{}]", Vec::from_iter(rows).join(","));
    assert!(rows.len() > 64 * 1024);
    rows
}

#[test]
fn a_test_loads_as_many_rows_as_a_year_brings() {
    let app = |source: &str| {
        format!(
            r#"type Catch = {{ id: string, boat: string, species: string, kg: number }}

{source}
component App:
  resource catches = loadCatches() as shape Catch[] else empty()
  state boat = "Boat 1"
  derive mine = catches.filter(c => c.boat == boat)
  action next():
    boat = "Boat 0"
  view:
    column:
      text `${{mine.length}} of ${{catches.length}}` testId="total"
      button "Next" press=next testId="next"
"#
        )
    };
    for (source, answer) in [
        (
            r#"source loadCatches() -> Catch[]:
  url "https://api.example.com/catches"
"#,
            r#"answer fetch "https://api.example.com/catches" with 200"#,
        ),
        ("", r#"answer call "loadCatches" with"#),
    ] {
        let tests = format!(
            "test \"a year\":\n  {answer} {}\n  reload\n  clock data\n  tap \"next\"\n  expect text \"total\" == \"267 of 2400\"\n",
            year()
        );
        let outcome = run_fixture(&app(source), &tests);
        let rows = failures(&outcome);
        assert!(
            outcome.findings.is_empty() && rows.len() == 1 && rows[0].1.is_empty(),
            "{answer}: {:?} {rows:?}",
            outcome.findings
        );
    }
}

#[test]
fn a_long_list_meets_the_step_limit_in_a_test() {
    let app = r#"type Catch = { id: string, boat: string, species: string, kg: number }

source loadCatches() -> Catch[]:
  url "https://api.example.com/catches"

component App:
  resource catches = loadCatches() as shape Catch[] else empty()
  state pairs = 0
  action count():
    pairs = catches.filter(c => catches.filter(d => d.boat == c.boat).length > 1).length
  view:
    column:
      text `${pairs}` testId="pairs"
      button "Count" press=count testId="count"
"#;
    let tests = format!(
        "answer fetch \"https://api.example.com/catches\" with 200 {}\n\ntest \"a year\":\n  clock data\n  tap \"count\"\n  expect text \"pairs\" == \"2400\"\n",
        year()
    );
    let outcome = run_fixture(app, &tests);
    let rows = failures(&outcome);
    assert!(rows[0].1.iter().any(|why| why.contains("step")), "{rows:?}");
}
