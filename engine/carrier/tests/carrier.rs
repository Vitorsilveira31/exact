//! The carrier's two ends over a real pipe. This test binary is the carrier: re-run with
//! `EXACT_CARRIER_PROBE` set, its test `carrier` serves a probe data source on standard
//! input and output, as a built carrier's `main` serves the app's; with it set to `glued`,
//! the seed: a serve loop that writes each answer straight after whatever the app printed.
use exact_data_seam::{Answer, DataError, DataSource, Native, Store, Value};
use exact_engine_api::{CallFailureKind, Reply};
use exact_engine_carrier::{
    serve, Adapter, Answered, Asked, Carrier, Given, Heard, Need, SourceHost, Waking, MARK,
};
use std::io::Write;
use std::process::Command;
use std::sync::atomic::{AtomicU64, Ordering::SeqCst};
use std::sync::{mpsc, Arc};
use std::time::Duration;

struct Probe;
impl DataSource for Probe {
    fn query(&mut self, source: &str, args: &[Value]) -> Result<Value, DataError> {
        match source {
            "echo" => Ok(Value::list(args.to_vec())),
            "error" => Err(DataError::Unavailable("no line today".into())),
            "panic" => panic!("the probe panics"),
            "abort" => std::process::abort(),
            "print" => {
                let mut out = std::io::stdout().lock();
                let _ = write!(out, "output the app did not end").and_then(|()| out.flush());
                Ok(Value::list(vec![]))
            }
            other => Err(DataError::UnknownSource(other.into())),
        }
    }
}

#[test]
fn carrier() {
    match std::env::var("EXACT_CARRIER_PROBE").as_deref() {
        Ok("glued") => glued(),
        Ok("streams") => serve(Streams::default()),
        Ok("keeps") => serve(Keeps(GRANT)),
        Ok(_) => serve(Probe),
        Err(_) => return,
    }
    std::process::exit(0);
}

/// Counts to three on a thread of its own. Each step waits for the one before to be read.
#[derive(Default)]
struct Streams {
    native: Native,
    count: Arc<AtomicU64>,
    read: Option<mpsc::Sender<()>>,
}

impl DataSource for Streams {
    fn native(&self) -> Option<Native> {
        Some(self.native.clone())
    }

    fn query(&mut self, _: &str, _: &[Value]) -> Result<Value, DataError> {
        let read = self.read.get_or_insert_with(|| {
            let (read, reads) = mpsc::channel();
            let (count, wake) = (self.count.clone(), self.native.waker());
            std::thread::spawn(move || {
                for (step, ()) in (1..=3).zip(reads) {
                    count.store(step, SeqCst);
                    wake.wake_by_ref();
                }
            });
            read
        });
        let step = self.count.load(SeqCst);
        let _ = read.send(());
        Ok(Value::Number(step as f64))
    }
}

#[test]
fn a_source_wakes_its_session_from_a_thread_of_its_own() {
    let (mut carrier, heard) = started_as("streams");
    let mut key = 1;
    ask(&mut carrier, key, "count", vec![]);
    // Each wake asks once more, as a session does. The last answer is the last step.
    loop {
        match next(&heard) {
            Heard::Woke => {
                key += 1;
                ask(&mut carrier, key, "count", vec![]);
            }
            Heard::Answered(Answered {
                reply: Reply::Called(Ok(value)),
                ..
            }) if value == Value::Number(3.).to_bytes() => break,
            Heard::Answered(_) => {}
            other => panic!("{other:?}"),
        }
    }
}

#[derive(Default)]
struct Quiet(Native);

impl DataSource for Quiet {
    fn native(&self) -> Option<Native> {
        Some(self.0.clone())
    }

    fn query(&mut self, _: &str, _: &[Value]) -> Result<Value, DataError> {
        Ok(Value::Unit)
    }
}

#[test]
fn wakes_join_until_the_next_query_and_end_with_the_source() {
    let source = Quiet::default();
    let (wake, native) = (source.0.waker(), source.0.clone());
    let heard = Arc::new(AtomicU64::new(0));
    let hearing = heard.clone();
    let mut source = Waking::new(source, move || {
        hearing.fetch_add(1, SeqCst);
    });
    let elsewhere = wake.clone();
    std::thread::spawn(move || elsewhere.wake()).join().unwrap();
    wake.wake_by_ref();
    native.changed("a topic");
    assert_eq!(heard.load(SeqCst), 1);
    source.answer("count", &Value::list(vec![]).to_bytes());
    wake.wake_by_ref();
    assert_eq!(heard.load(SeqCst), 2);
    source.answer("count", &Value::list(vec![]).to_bytes());
    drop(source);
    wake.wake();
    assert_eq!(heard.load(SeqCst), 2);
}

const GRANT: &str = "secret.keep token";

/// Replaces the kept token with its argument and answers with the old one.
struct Keeps(&'static str);

impl DataSource for Keeps {
    fn grants(&self) -> &str {
        self.0
    }

    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }

    fn answer(
        &mut self,
        store: &mut Store,
        source: &str,
        args: &[Value],
    ) -> Result<Answer, DataError> {
        let old = store.get("token").unwrap_or("none").to_owned();
        match args.first().and_then(Value::as_str) {
            Some(new) => store.set("token", new)?,
            None => store.forget("token")?,
        }
        match source {
            "swap" => Ok(Value::str(&old).into()),
            _ => Err(DataError::Unavailable("after the write".into())),
        }
    }
}

/// Keeps `token`, and stops waiting for the query at the given need.
struct Keeper {
    token: Option<String>,
    drop_at: usize,
    asked: Vec<Need>,
}

impl SourceHost for Keeper {
    fn give(&mut self, need: Need) -> Given {
        self.asked.push(need.clone());
        if self.asked.len() == self.drop_at {
            return Given::Dropped;
        }
        match need {
            Need::Read(names) => {
                assert_eq!(names, ["token"]);
                Given::Secrets(
                    self.token
                        .iter()
                        .map(|t| ("token".into(), t.clone()))
                        .collect(),
                )
            }
            Need::Keep(writes) => {
                for (name, value) in writes {
                    assert_eq!(name, "token");
                    self.token = value;
                }
                Given::Kept
            }
            Need::Storage(_) => panic!("this source asks only for a secret"),
        }
    }
}

fn swapped(grants: &'static str, source: &str, drop_at: usize) -> (Reply, Keeper) {
    let mut host = Keeper {
        token: Some("old".into()),
        drop_at,
        asked: vec![],
    };
    let args = Value::list(vec![Value::str("new")]).to_bytes();
    let reply = Adapter(Keeps(grants)).answer_with(source, &args, &mut host);
    (reply, host)
}

fn why(reply: Reply) -> String {
    match reply {
        Reply::Called(Err(failure)) => failure.message,
        other => panic!("{other:?}"),
    }
}

#[test]
fn a_query_keeps_a_secret_only_when_it_answers_a_session_that_still_waits() {
    let (reply, host) = swapped(GRANT, "swap", 0);
    assert_eq!(reply, Reply::Called(Ok(Value::str("old").to_bytes())));
    assert_eq!(host.token.as_deref(), Some("new"));
    assert_eq!(host.asked.len(), 2);

    let (reply, host) = swapped(GRANT, "fails", 0);
    assert_eq!(why(reply), "fails: after the write");
    assert_eq!(host.token.as_deref(), Some("old"));

    for drop_at in [1, 2] {
        let (reply, host) = swapped(GRANT, "swap", drop_at);
        assert!(why(reply).contains("no longer waits"));
        assert_eq!(host.token.as_deref(), Some("old"));
    }
}

#[test]
fn a_secret_without_a_plain_grant_is_refused_by_name() {
    for (grants, said) in [
        ("", "swap: secret token is not granted"),
        ("secret.keep other", "swap: secret token is not granted"),
        (
            "secret.keep token user-presence",
            "cannot lock secret token",
        ),
        ("secret.kept token", "secret.kept"),
    ] {
        let mut host = Others(vec![]);
        let args = Value::list(vec![]).to_bytes();
        let said_by_host = why(Adapter(Keeps(grants)).answer_with("swap", &args, &mut host));
        assert!(said_by_host.contains(said), "{grants}: {said_by_host}");
        assert!(host.0.iter().all(|need| matches!(need, Need::Read(_))));
    }
    let reply = Adapter(Keeps(GRANT)).answer("swap", &Value::list(vec![]).to_bytes());
    assert!(why(reply).contains("this host keeps no secrets"));
}

/// Keeps nothing yet.
struct Others(Vec<Need>);

impl SourceHost for Others {
    fn give(&mut self, need: Need) -> Given {
        self.0.push(need);
        Given::Secrets(Default::default())
    }
}

#[test]
fn a_need_crosses_the_pipe_before_the_calls_that_were_queued_meanwhile() {
    let (mut carrier, heard) = started_as("keeps");
    ask(&mut carrier, 1, "swap", vec![Value::str("one")]);
    ask(&mut carrier, 2, "swap", vec![]);
    let kept = |value: Option<&str>| vec![("token".to_owned(), value.map(String::from))];
    for (key, held, keeps) in [(1, None, Some("one")), (2, Some("one"), None)] {
        assert_eq!(
            next(&heard),
            Heard::Needs(key, Need::Read(vec!["token".into()]))
        );
        let held = held.map(|v: &str| ("token".to_owned(), v.to_owned()));
        carrier
            .give(Given::Secrets(held.into_iter().collect()))
            .unwrap();
        assert_eq!(next(&heard), Heard::Needs(key, Need::Keep(kept(keeps))));
        carrier.give(Given::Kept).unwrap();
        let Heard::Answered(answered) = next(&heard) else {
            panic!("no answer");
        };
        assert_eq!(answered.key, key);
    }
}

/// The seed's serve loop: an answer starts wherever the output stands.
fn glued() {
    use std::io::BufRead;
    let mut adapter = Adapter(Probe);
    for line in std::io::stdin().lock().lines() {
        let asked: Asked = serde_json::from_str(&line.unwrap()).unwrap();
        let reply = adapter.answer(&asked.source, &asked.args);
        let answered = serde_json::to_string(&Answered {
            key: asked.key,
            reply,
        })
        .unwrap();
        let mut out = std::io::stdout().lock();
        writeln!(out, "{MARK}{answered}")
            .and_then(|()| out.flush())
            .unwrap();
    }
}

fn started() -> (Carrier, mpsc::Receiver<Heard>) {
    started_as("serve")
}

fn started_as(probe: &str) -> (Carrier, mpsc::Receiver<Heard>) {
    let mut command = Command::new(std::env::current_exe().unwrap());
    command.args(["carrier", "--exact", "--test-threads=1"]);
    command.env("EXACT_CARRIER_PROBE", probe);
    let (tell, heard) = mpsc::channel();
    let carrier = Carrier::start(command, move |h| drop(tell.send(h))).unwrap();
    (carrier, heard)
}

fn ask(carrier: &mut Carrier, key: u64, source: &str, args: Vec<Value>) {
    let args = Value::list(args).to_bytes();
    let asked = Asked {
        key,
        source: source.into(),
        args,
    };
    carrier.ask(&asked).unwrap();
}

fn next(heard: &mpsc::Receiver<Heard>) -> Heard {
    heard
        .recv_timeout(Duration::from_secs(30))
        .expect("the carrier answers")
}

fn failed(heard: Heard, key: u64) -> (CallFailureKind, String) {
    match heard {
        Heard::Answered(Answered {
            key: k,
            reply: Reply::Called(Err(f)),
        }) if k == key => (f.kind, f.message),
        other => panic!("{key}: {other:?}"),
    }
}

/// Five calls through the pipe: each answered in order, a failure and a panic named by
/// their source, and an answer after output the app did not end still heard.
fn answered_in_order(probe: &str) -> Result<(), String> {
    let (mut carrier, heard) = started_as(probe);
    ask(&mut carrier, 1, "echo", vec![Value::Number(3.)]);
    ask(&mut carrier, 2, "error", vec![]);
    ask(&mut carrier, 3, "panic", vec![]);
    ask(&mut carrier, 4, "print", vec![]);
    ask(&mut carrier, 5, "echo", vec![Value::str("after")]);
    let echoed = Value::list(vec![Value::Number(3.)]).to_bytes();
    let first = Answered {
        key: 1,
        reply: Reply::Called(Ok(echoed)),
    };
    // The first answer follows output the test harness did not end.
    let heard_first = next(&heard);
    if heard_first != Heard::Answered(first) {
        return Err(format!("the first answer: {heard_first:?}"));
    }
    let (kind, message) = failed(next(&heard), 2);
    assert_eq!(kind, CallFailureKind::Unavailable);
    assert!(
        message.starts_with("error: ") && message.contains("no line today"),
        "{message}"
    );
    let (kind, message) = failed(next(&heard), 3);
    assert_eq!(kind, CallFailureKind::Unavailable);
    assert!(
        message.starts_with("panic: the function panicked: the probe panics"),
        "{message}"
    );
    // What the app prints is not an answer; the carrier answers on after it and after a panic.
    let printed = Value::list(vec![]).to_bytes();
    let fourth = Heard::Answered(Answered {
        key: 4,
        reply: Reply::Called(Ok(printed)),
    });
    let heard_fourth = next(&heard);
    if heard_fourth != fourth {
        return Err(format!("after the app's output: {heard_fourth:?}"));
    }
    assert!(matches!(
        next(&heard),
        Heard::Answered(Answered { key: 5, .. })
    ));
    Ok(())
}

#[test]
fn each_call_is_answered_in_order_and_a_failure_names_its_source() {
    answered_in_order("serve").unwrap();
}

#[test]
fn seeded_an_answer_written_after_unended_output_is_not_heard() {
    let refused = answered_in_order("glued").unwrap_err();
    assert!(
        refused.starts_with("the first answer: Answered(Answered { key: 2"),
        "{refused}"
    );
}

#[test]
fn a_carrier_that_dies_is_heard_ending_once() {
    let (mut carrier, heard) = started();
    ask(&mut carrier, 1, "abort", vec![]);
    assert_eq!(next(&heard), Heard::Ended("its output closed".into()));
    let status = carrier.end();
    #[cfg(unix)]
    assert!(status.contains("signal"), "{status}");
    #[cfg(windows)]
    assert_ne!(status, std::process::ExitStatus::default().to_string());
    assert!(heard.recv_timeout(Duration::from_millis(200)).is_err());
}

#[test]
fn a_command_that_does_not_start_is_refused() {
    let command = Command::new("/nonexistent/exact-carrier");
    let refused = Carrier::start(command, |_| {}).err().unwrap();
    assert!(
        refused.starts_with("the carrier did not start"),
        "{refused}"
    );
}

#[test]
fn serve_on_reuses_buffers_across_shrinking_and_growing_replies() {
    use exact_engine_carrier::serve_on;
    let big = Value::list(vec![Value::str(&"x".repeat(4096))]).to_bytes();
    let small = Value::list(vec![Value::Number(7.)]).to_bytes();
    let mut input = String::new();
    for (key, args) in [
        (1u64, big.clone()),
        (2u64, small.clone()),
        (3u64, big.clone()),
    ] {
        let asked = Asked {
            key,
            source: "echo".into(),
            args,
        };
        input.push_str(&serde_json::to_string(&asked).unwrap());
        input.push('\n');
    }
    let mut out = Vec::new();
    serve_on(Probe, std::io::Cursor::new(input.into_bytes()), &mut out);
    let text = String::from_utf8(out).unwrap();
    let answers: Vec<Answered> = text
        .lines()
        .filter_map(|l| l.strip_prefix(MARK))
        .map(|j| serde_json::from_str(j).unwrap())
        .collect();
    assert_eq!(answers.len(), 3);
    assert_eq!(
        answers[0],
        Answered {
            key: 1,
            reply: Reply::Called(Ok(big.clone()))
        }
    );
    assert_eq!(
        answers[1],
        Answered {
            key: 2,
            reply: Reply::Called(Ok(small))
        }
    );
    assert_eq!(
        answers[2],
        Answered {
            key: 3,
            reply: Reply::Called(Ok(big))
        }
    );
}
