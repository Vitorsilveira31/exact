//! What `exact test` says about an answer that does not fit the type the app declared.
use super::expect_no_failures_tests::ITEMS;
use super::*;

const TYPES: &str = r#"enum Kind = "small" | "large"
type Row = { id: string, kind: Kind }
type Page = { rows: Row[2] }
"#;

const VIEW: &str = r#"
  view:
    column:
      text `${page.rows.length} rows` testId="rows"
      match failure(page):
        case none:
          text "fine" testId="why"
        case some(f):
          text f.code testId="why"
"#;

/// Each warning beside the tests.
fn warnings(outcome: &exact_op::Outcome) -> Vec<&str> {
    let warned = outcome.findings.iter();
    let warned = warned.filter(|f| f.severity == exact_diag::Severity::Warning);
    warned.map(|f| f.message.as_str()).collect()
}

const LONG: &str = "the app could not use a reply: load: the answer does not fit its type: \
                    Page.rows: list length 3 exceeds the declared maximum 2";
const KIND: &str = "the app could not use a reply: load: the answer does not fit its type: \
                    Page.rows[1].kind: a string outside the declared enum";

#[test]
fn an_answer_that_does_not_fit_its_type_is_named_beside_the_test_without_its_content() {
    let app = format!(
        "{TYPES}source load() -> Page:\n  url \"https://fixture.example/rows\"\n\
         component App:\n  resource page = load() as shape Page else empty(){VIEW}"
    );
    let outcome = run_fixture(
        &app,
        r#"test "long":
  answer fetch "https://fixture.example/rows" with 200 {"rows":[{"id":"private","kind":"small"},{"id":"b","kind":"small"},{"id":"c","kind":"small"}]}
  clock data
  expect text "why" == "shape"
test "long again, and a step that cannot run":
  answer fetch "https://fixture.example/rows" with 200 {"rows":[{"id":"private","kind":"small"},{"id":"b","kind":"small"},{"id":"c","kind":"small"}]}
  clock data
  tap "missing"
test "a kind, and a step that cannot run":
  answer fetch "https://fixture.example/rows" with 200 {"rows":[{"id":"a","kind":"small"},{"id":"b","kind":"private"}]}
  clock data
  tap "missing"
test "a number, which the assertion names":
  answer fetch "https://fixture.example/rows" with 200 {"rows":[{"id":7,"kind":"small"}]}
  clock data
  expect no failures
test "a refusal by the server":
  answer fetch "https://fixture.example/rows" with 400
  clock data
  expect text "why" == "error"
"#,
    );
    let failed = failures(&outcome);
    let counts: Vec<_> = failed.iter().map(|(_, failures)| failures.len()).collect();
    assert_eq!(counts, [0, 1, 1, 1, 0], "{:?}", outcome.findings);
    assert!(
        failed[3].1[0].contains("the answer does not fit its type"),
        "{failed:?}"
    );
    let warned = warnings(&outcome);
    let long =
        ["long", "long again, and a step that cannot run"].map(|test| format!("{test}: {LONG}"));
    let kind = format!("a kind, and a step that cannot run: {KIND}");
    assert_eq!(warned, [long.as_slice(), &[kind]].concat());
}

#[test]
fn a_function_whose_answer_does_not_fit_its_type_is_named_without_its_content() {
    let dir = Dir::fresh().unwrap();
    let write = |name: &str, text: &str| std::fs::write(dir.0.join(name), text).unwrap();
    write(
        "app.json",
        r#"{"app":{"id":"dev.exact.items","name":"Items"}}"#,
    );
    let app = format!(
        "{TYPES}component App:\n  state which = \"long\"\n  action next():\n    which = \"kind\"\n  \
         resource page = load(which) as shape Page else empty(){VIEW}      \
         button \"Next\" press=next testId=\"next\"\n"
    );
    write("app.contract", &app);
    write("app.ts", "export { load } from './items';");
    write(
        "items.ts",
        r#"export function load(which: string) {
  const row = (kind: string) => ({ id: "private", kind });
  return { rows: which === "long" ? [row("small"), row("small"), row("small")] : [row("small"), row("private")] };
}"#,
    );
    write(
        "app.test.contract",
        r#"test "both":
  clock settle
  expect text "why" == "shape"
  tap "next"
  clock settle
  expect text "why" == "shape"
"#,
    );
    let outcome = crate::cli::test_with_builder(&request(&dir.0, "app.test.contract"), ITEMS);
    assert!(failures(&outcome)[0].1.is_empty(), "{:?}", outcome.findings);
    let warned = warnings(&outcome);
    assert_eq!(
        warned,
        [format!("both: {LONG}"), format!("both: {KIND}")],
        "{:?}",
        outcome.findings
    );
}

#[test]
fn a_reply_whose_action_is_refused_is_named_beside_the_test() {
    let outcome = run_fixture(
        r#"source save() -> number:
  url "https://fixture.example/save"
  method "POST"
component App:
  state share = 0
  state total = 0
  mutation saved as shape number then land
  action land:
    share = 1 / total
  action start:
    send saved = save()
  view:
    button "Save" press=start testId="save"
"#,
        r#"test "land":
  answer fetch "https://fixture.example/save" with 200 7
  tap "save"
  clock settle
"#,
    );
    assert!(failures(&outcome)[0].1.is_empty(), "{:?}", outcome.findings);
    let warned = warnings(&outcome);
    let [warning] = warned.as_slice() else {
        panic!("{:?}", outcome.findings);
    };
    let says = "land: the app could not use a reply: ";
    assert!(
        warning.starts_with(says) && warning.contains("NonFiniteValue"),
        "{warning}"
    );
}
