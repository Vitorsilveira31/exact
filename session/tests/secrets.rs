//! A Rust data source that keeps a secret (LLP 1172.005 E20). This test binary is the app's
//! carrier: re-run with `EXACT_TEST_KEEPS` set to a grant line, its test `carrier` serves.
mod support;

use exact_data_seam::{Answer, DataError, DataSource, Store, Value};
use exact_session::test_driver::{parse, run, CompileMode, TestResult};
use std::sync::Arc;

struct Account(String);

impl DataSource for Account {
    fn grants(&self) -> &str {
        &self.0
    }

    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }

    /// The token, then what follows it is kept.
    fn answer(&mut self, store: &mut Store, _: &str, args: &[Value]) -> Result<Answer, DataError> {
        let token = store.get("token").unwrap_or("none").to_owned();
        if let Some(next) = args[0].as_str().filter(|next| !next.is_empty()) {
            store.set("token", next)?;
        }
        Ok(Value::str(&token).into())
    }
}

#[test]
fn carrier() {
    if let Ok(grants) = std::env::var("EXACT_TEST_KEEPS") {
        exact_engine_carrier::serve(Account(grants));
        std::process::exit(0);
    }
}

const APP: &str = r#"component App:
  state next = ""
  action keep:
    next = "second"
  action again:
    next = ""
  resource token = token(next) as shape string
  view:
    column:
      button "Keep" press=keep testId="keep"
      button "Again" press=again testId="again"
      match token:
        Ok(value):
          text value testId="token"
        Failed(error):
          text error.message testId="token"
        Pending:
          text "loading" testId="token"
"#;

fn tested(name: &str, grant: &'static str, steps: &str) -> TestResult {
    let scratch = support::Scratch::new(name);
    let app = &scratch.0;
    let write = |name: &str, text: &str| {
        let file = app.join(name);
        std::fs::create_dir_all(file.parent().unwrap()).unwrap();
        std::fs::write(file, text).unwrap();
    };
    write("app.contract", APP);
    write(
        "app.json",
        r#"{"name":"Keeps","app":{"id":"com.example.keeps","name":"Keeps"}}"#,
    );
    write("data/Cargo.toml", "[package]\nname = \"keeps\"\n");
    write(
        "data/src/lib.rs",
        "impl DataSource for Account {\n    fn grants(&self) -> &str {\n        \"secret.keep token\"\n    }\n}\n",
    );
    let carrying: exact_session::Carrying = Arc::new(move |_| {
        Ok(Box::new(move || {
            let mut command = std::process::Command::new(std::env::current_exe().unwrap());
            command.args(["carrier", "--exact", "--test-threads=1"]);
            command.env("EXACT_TEST_KEEPS", grant);
            command
        }))
    });
    let source = format!("test \"the token\":\n{steps}");
    let tests = parse(app, &source, CompileMode::Authored).unwrap();
    let ran = run(
        app,
        carrying,
        &tests[0],
        CompileMode::Authored,
        |_, result| Ok(result),
    );
    ran.unwrap().0
}

fn passes(name: &str, grant: &'static str, steps: &str) {
    let result = tested(name, grant, steps);
    assert_eq!(
        (result.unknown, result.assertions, result.failures),
        (None, vec![], vec![])
    );
}

#[test]
fn a_query_reads_and_keeps_the_secret_of_its_test() {
    passes(
        "kept",
        "secret.keep token",
        r#"  stored secret "token" "first"
  clock settle
  expect text "token" == "first"
  tap "keep"
  clock settle
  expect text "token" == "first"
  tap "again"
  clock settle
  expect text "token" == "second"
"#,
    );
    // Each test starts with its own store.
    passes(
        "empty",
        "secret.keep token",
        "  clock settle\n  expect text \"token\" == \"none\"\n",
    );
}

#[test]
fn a_failed_store_or_a_missing_grant_fails_the_query_by_name() {
    passes(
        "failing",
        "secret.keep token",
        r#"  fail secret "token" as unavailable
  clock settle
  expect text "token" == "token: `fail secret \"token\"` failed this operation"
"#,
    );
    passes(
        "ungranted",
        "",
        "  clock settle\n  expect text \"token\" == \"token: secret token is not granted\"\n",
    );
}
