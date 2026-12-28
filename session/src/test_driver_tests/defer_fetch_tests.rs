use super::*;

/// A test named `fails at N:` has one failure, on line N. `exact verify` runs the same files in
/// `session/verify/src/authored_tests.rs`.
fn run(fixture: &str, summary: &str) -> exact_op::Outcome {
    let fixtures = Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures");
    let out = exact_test(&fixtures.join(fixture), "app.test.contract");
    assert_eq!(out.text, summary, "{:?}", out.findings);
    let mut found = out.findings.iter();
    for (name, failures) in failures(&out) {
        let Some(line) = name.strip_prefix("fails at ") else {
            assert!(failures.is_empty(), "{name}: {failures:?}");
            continue;
        };
        assert_eq!(failures.len(), 1, "{name}: {failures:?}");
        let line: usize = line.split(':').next().unwrap().parse().unwrap();
        let finding = found.next().unwrap();
        assert_eq!(
            finding.range.as_ref().unwrap().line,
            line,
            "{name}: {failures:?}"
        );
    }
    assert!(found.next().is_none());
    out
}

#[test]
fn seeded_deferred_fetches_land_when_the_test_releases_them() {
    run("late-replies", "16 tests, 8 failed");
}

#[test]
fn seeded_deferred_calls_land_when_the_test_releases_them() {
    let out = run("held-calls", "17 tests, 5 failed");
    let tests = out.result["tests"].as_array().unwrap();
    let replaced = tests.iter().find(|t| {
        let name = t["name"].as_str().unwrap();
        name.contains("a replaced read has none")
    });
    let inputs = replaced.unwrap()["inputs"].as_array().unwrap();
    let delivered = inputs.iter().filter(|i| {
        let input = i.as_str().unwrap();
        input.starts_with("deliver ")
    });
    // Two replies at launch and the newer of the two held ones.
    assert_eq!(delivered.count(), 3, "{inputs:?}");
}

#[test]
fn before_data_holds_a_failed_request() {
    let shown = "\"Could not load the item\"";
    let code = "(match failure(item) { case some(f) => f.code, case none => \"\" })";
    assert!(APP.contains(shown));
    let out = run_fixture(
        &APP.replace(shown, code),
        r#"test "the first step sees the loading screen":
  before data
  fail fetch "https://fixture.example/item" as timeout times 1
  expect text "status" == "Loading"
  expect tree missing "failure"
  clock data
  expect text "failure" == "timeout"
  clock data
  expect text "failure" == "timeout"
test "a deferral takes the held failure":
  before data
  fail fetch "https://fixture.example/item" as timeout times 1
  defer fetch "https://fixture.example/item"
  clock data
  expect tree missing "failure"
  release fetch "https://fixture.example/item"
  expect text "failure" == "timeout"
test "without a hold the failure is immediate":
  fail fetch "https://fixture.example/item" as timeout times 1
  expect text "failure" == "timeout"
"#,
    );
    assert_eq!(out.text, "3 tests, 0 failed", "{:?}", out.findings);
    for test in out.result["tests"].as_array().unwrap() {
        assert_eq!(test["injected"].as_array().unwrap().len(), 1, "{test}");
    }
}

#[test]
fn a_deferral_holds_a_browser_dismissal() {
    let out = run_fixture(
        r#"type BrowserResult = { action: string }
component App:
  mutation browser as shape BrowserResult
  action launch:
    send browser = openBrowser("https://example.org")
  view:
    button("Open", press=launch, disabled=pending(browser), testId="open")
"#,
        r#"test "dismissed later":
  defer call "openBrowser"
  tap "open"
  tap "@browser" dismissed
  clock settle
  expect state browser == none
  release call "openBrowser"
  expect state browser.action == "dismissed"
test "never released":
  defer call "openBrowser"
  tap "open"
  tap "@browser" dismissed
"#,
    );
    assert_eq!(out.text, "2 tests, 0 failed", "{:?}", out.findings);
}

#[test]
fn a_deferral_of_an_undeclared_call_names_the_declared_ones() {
    let app = "component App:\n  resource rows = load() as shape string else empty()\n  view:\n    text rows\n";
    for step in ["defer call", "release call"] {
        let out = run_fixture(app, &format!("test \"t\"\n  {step} \"loa\"\n"));
        let why = format!("{step} names undeclared app source \"loa\"; declared app sources: load");
        assert!(out.findings[0].message.contains(&why), "{:?}", out.findings);
    }
}
