//! A Rust data source that streams from a thread of its own (LLP 1172.005 E20). This test
//! binary is the app's carrier: re-run with `EXACT_TEST_STREAM`, its test `carrier` serves.
mod support;

use exact_data_seam::{DataError, DataSource, Native, Value};
use exact_session::test_driver::{parse, run, CompileMode};
use std::sync::{
    atomic::{AtomicU64, Ordering::SeqCst},
    mpsc::{channel, Sender},
    Arc,
};

/// Each value arrives only once the one before it was read, so a lost wake stops the feed.
#[derive(Default)]
struct Feed {
    native: Native,
    latest: Arc<AtomicU64>,
    read: Option<Sender<()>>,
}

impl DataSource for Feed {
    fn native(&self) -> Option<Native> {
        Some(self.native.clone())
    }

    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        if source != "latest" {
            return Err(DataError::UnknownSource(source.into()));
        }
        let read = self.read.get_or_insert_with(|| {
            let (read, reads) = channel();
            let (latest, wake) = (self.latest.clone(), self.native.waker());
            std::thread::spawn(move || {
                for (n, ()) in (1..=5).zip(reads) {
                    latest.store(n, SeqCst);
                    wake.wake_by_ref();
                }
            });
            read
        });
        let value = self.latest.load(SeqCst);
        let _ = read.send(());
        Ok(Value::Number(value as f64))
    }
}

#[test]
fn carrier() {
    if std::env::var_os("EXACT_TEST_STREAM").is_some() {
        exact_engine_carrier::serve(Feed::default());
        std::process::exit(0);
    }
}

#[test]
fn a_stream_from_a_thread_reaches_the_view() {
    let scratch = support::Scratch::new("streaming");
    let app = &scratch.0;
    std::fs::write(
        app.join("app.contract"),
        "component App:\n  resource latest = latest() as shape number\n  view:\n    text latest.toString() testId=\"latest\"\n",
    )
    .unwrap();
    std::fs::write(
        app.join("app.json"),
        r#"{"name":"Feed","app":{"id":"com.example.feed","name":"Feed"}}"#,
    )
    .unwrap();
    let carrying: exact_session::Carrying = Arc::new(|_| {
        Ok(Box::new(|| {
            let mut command = std::process::Command::new(std::env::current_exe().unwrap());
            command.args(["carrier", "--exact", "--test-threads=1"]);
            command.env("EXACT_TEST_STREAM", "1");
            command
        }))
    });
    let tests = parse(
        app,
        "test \"the last value\":\n  clock until state latest == 5 within 30000\n  expect text \"latest\" == \"5\"\n",
        CompileMode::Authored,
    )
    .unwrap();
    let failed = run(
        app,
        carrying,
        &tests[0],
        CompileMode::Authored,
        |_, result| Ok((result.unknown, result.assertions, result.failures)),
    );
    assert_eq!(failed.unwrap().0, (None, vec![], vec![]));
}
