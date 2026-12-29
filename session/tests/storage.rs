//! A Rust data source that keeps a file (LLP 1172.005 E20). This test binary is the app's carrier:
//! re-run with `EXACT_TEST_FILES` set, its test `carrier` serves.
mod support;

use exact_data_seam::{storage, Answer, DataError, DataSource, Outcome, Store, Value};
use exact_session::test_driver::{parse, run, CompileMode};
use std::sync::Arc;

const NOTE: &str = "app:/data/note.txt";

/// Answers with the note, then replaces it with the argument if there is one.
struct Notes(Option<String>);

impl DataSource for Notes {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }

    fn answer(&mut self, _: &mut Store, _: &str, _: &[Value]) -> Result<Answer, DataError> {
        self.0 = None;
        let read = storage::request("fs.readFile", &[("path", NOTE)]);
        Ok(Answer::Later(read))
    }

    fn parse(
        &mut self,
        _: &mut Store,
        _: &str,
        args: &[Value],
        outcome: Outcome,
    ) -> Result<Answer, DataError> {
        if let Some(note) = &self.0 {
            storage::response(outcome)?;
            return Ok(Value::str(note).into());
        }
        let note = storage::file(outcome)?.unwrap_or_else(|| b"none".to_vec());
        let note = String::from_utf8(note).unwrap();
        let new = args[0].as_str().unwrap();
        if new.is_empty() {
            return Ok(Value::str(&note).into());
        }
        self.0 = Some(note);
        let write = storage::request("fs.writeFile", &[("path", NOTE), ("text", new)]);
        Ok(Answer::Later(write))
    }
}

#[test]
fn carrier() {
    if std::env::var_os("EXACT_TEST_FILES").is_some() {
        exact_engine_carrier::serve(Notes(None));
        std::process::exit(0);
    }
}

const APP: &str = r#"component App:
  state next = ""
  action keep:
    next = "first"
  action again:
    next = ""
  resource note = note(next) as shape string
  view:
    column:
      button "Keep" press=keep testId="keep"
      button "Again" press=again testId="again"
      match note:
        Ok(value):
          text value testId="note"
        Failed(error):
          text error.message testId="note"
        Pending:
          text "loading" testId="note"
"#;

fn passes(name: &str, grants: &str, steps: &str) {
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
        r#"{"name":"Notes","app":{"id":"com.example.notes","name":"Notes"}}"#,
    );
    write("data/Cargo.toml", "[package]\nname = \"notes\"\n");
    write(
        "data/src/lib.rs",
        &format!("impl DataSource for Notes {{\n    fn grants(&self) -> &str {{\n        \"{grants}\"\n    }}\n}}\n"),
    );
    let carrying: exact_session::Carrying = Arc::new(|_| {
        Ok(Box::new(|| {
            let mut command = std::process::Command::new(std::env::current_exe().unwrap());
            command.args(["carrier", "--exact", "--test-threads=1"]);
            command.env("EXACT_TEST_FILES", "1");
            command
        }))
    });
    let source = format!("test \"the note\":\n{steps}");
    let tests = parse(app, &source, CompileMode::Authored).unwrap();
    let mode = CompileMode::Authored;
    let ran = run(app, carrying, &tests[0], mode, |_, result| Ok(result));
    let result = ran.unwrap().0;
    assert_eq!(
        (result.unknown, result.assertions, result.failures),
        (None, vec![], vec![])
    );
}

#[test]
fn a_query_answers_after_the_file_it_reads_and_writes() {
    passes(
        "files",
        r"fs.read app:/data\nfs.write app:/data",
        r#"  clock settle
  expect text "note" == "none"
  tap "keep"
  clock settle
  expect text "note" == "none"
  tap "again"
  clock settle
  expect text "note" == "first"
"#,
    );
    // Each test starts with folders of its own.
    passes(
        "no-files",
        "fs.read app:/data",
        "  clock settle\n  expect text \"note\" == \"none\"\n",
    );
}

#[test]
fn a_file_outside_the_grants_fails_the_query_by_name() {
    passes(
        "ungranted-file",
        "fs.write app:/data",
        "  clock settle\n  expect text \"note\" == \"note: fs.read app:/data/note.txt is not granted\"\n",
    );
}
