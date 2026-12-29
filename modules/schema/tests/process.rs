//! The module of `exact module install process`, beside a double of the interface that its build
//! generates. `exact-linux` builds and loads the real one.
#![cfg(any(target_os = "linux", target_os = "macos"))]
use implementation::Provider;
use std::{
    collections::VecDeque,
    env, fs,
    os::unix::fs::PermissionsExt,
    path::Path,
    process::Command,
    sync::{
        atomic::{AtomicBool, Ordering},
        mpsc, Arc,
    },
    thread,
    time::{Duration, Instant},
};

#[path = "../src/local/install/process/lib.rs"]
mod implementation;
#[allow(dead_code)]
#[path = "../../rust-runtime/stream.rs"]
mod stream;

#[path = "../../rust-runtime/later.rs"]
mod later;

/// The number of a line, its output and its text.
type Text = (f64, String, String);

/// What the module sends.
#[derive(Clone, Debug)]
enum Json {
    Line(Text),
    Result(api::ProcessResult),
    Done,
}

mod api {
    pub use super::stream::Sender;
    use super::{later, Json};
    use std::sync::{
        atomic::{AtomicBool, Ordering},
        mpsc, Arc, Mutex,
    };

    pub struct Context {
        pub cancelled: Arc<AtomicBool>,
        /// None once the call answers later.
        pub reply: Mutex<Option<mpsc::Sender<Result<Json, String>>>>,
    }

    impl Context {
        pub fn cancelled(&self) -> bool {
            self.cancelled.load(Ordering::Acquire)
        }

        pub fn later<T: Into<Json>>(
            &self,
            work: impl FnOnce(&dyn Fn() -> bool) -> Result<T, String> + Send + 'static,
        ) -> Result<T, String> {
            let reply = self.reply.lock().unwrap().take().unwrap();
            later::answer(Box::new(Reply(self.cancelled.clone(), reply)), work)
        }
    }

    struct Reply(Arc<AtomicBool>, mpsc::Sender<Result<Json, String>>);

    impl later::Reply for Reply {
        fn cancelled(&self) -> bool {
            self.0.load(Ordering::Acquire)
        }

        fn give(self: Box<Self>, result: Result<Json, String>) {
            let _ = self.1.send(result);
        }
    }

    pub struct RunArgs {
        pub command: String,
        pub args: Vec<String>,
        pub cwd: Option<String>,
        pub env: Option<String>,
    }

    pub struct StartArgs {
        pub command: String,
        pub args: Vec<String>,
        pub cwd: Option<String>,
        pub env: Option<String>,
        pub input: Option<String>,
    }

    pub struct WriteInputArgs {
        pub command: String,
        pub input: String,
        pub text: String,
    }

    pub struct CloseInputArgs {
        pub command: String,
        pub input: String,
    }

    #[derive(Clone, Debug)]
    pub struct ProcessResult {
        pub code: f64,
        pub stdout: String,
        pub stderr: String,
        pub env: String,
    }

    pub struct ProcessLine {
        pub number: f64,
        pub stream: String,
        pub text: String,
    }

    impl From<ProcessLine> for Json {
        fn from(line: ProcessLine) -> Self {
            Json::Line((line.number, line.stream, line.text))
        }
    }

    impl From<ProcessResult> for Json {
        fn from(result: ProcessResult) -> Self {
            Json::Result(result)
        }
    }

    impl From<bool> for Json {
        fn from(_: bool) -> Self {
            Json::Done
        }
    }

    impl From<()> for Json {
        fn from(_: ()) -> Self {
            Json::Done
        }
    }

    pub trait Operations {
        fn run(&mut self, context: &Context, args: RunArgs) -> Result<ProcessResult, String>;
        fn write_input(&mut self, context: &Context, args: WriteInputArgs) -> Result<bool, String>;
        fn close_input(&mut self, context: &Context, args: CloseInputArgs) -> Result<(), String>;
        fn start(
            &mut self,
            context: &Context,
            args: StartArgs,
            sender: Sender<ProcessLine>,
        ) -> Result<(), String>;
    }
}

use api::{CloseInputArgs, Context, Operations, RunArgs, StartArgs, WriteInputArgs};

const LIMIT: Duration = Duration::from_secs(30);

fn asks(command: &str, args: &[&str], env: Option<&str>) -> RunArgs {
    RunArgs {
        command: command.into(),
        args: args.iter().map(|arg| arg.to_string()).collect(),
        cwd: Some("/tmp".into()),
        env: env.map(str::to_owned),
    }
}

/// One call, as a host makes it. Its answer can come after the function has returned.
struct Call {
    cancelled: Arc<AtomicBool>,
    answer: mpsc::Receiver<Result<Json, String>>,
    deferred: bool,
}

impl Call {
    fn new<T: Into<Json>>(ask: impl FnOnce(&Context) -> Result<T, String>) -> Self {
        let (reply, answer) = mpsc::channel();
        let context = Context {
            cancelled: Arc::default(),
            reply: Some(reply).into(),
        };
        let result = ask(&context);
        let reply = context.reply.into_inner().unwrap();
        let deferred = reply.is_none();
        if let Some(reply) = reply {
            reply.send(result.map(Into::into)).unwrap();
        }
        let cancelled = context.cancelled;
        Self {
            cancelled,
            answer,
            deferred,
        }
    }

    fn answer(self) -> Result<Json, String> {
        let answer = self.answer.recv_timeout(LIMIT).expect("an answer");
        // No other one follows it.
        assert!(self.answer.recv_timeout(LIMIT).is_err());
        answer
    }

    fn result(self) -> Result<api::ProcessResult, String> {
        self.answer().map(|answer| match answer {
            Json::Result(result) => result,
            other => panic!("{other:?}"),
        })
    }
}

fn run(provider: &mut Provider, args: RunArgs) -> Result<api::ProcessResult, String> {
    Call::new(|context| provider.run(context, args)).result()
}

fn write(provider: &mut Provider, text: &str) -> Call {
    let args = WriteInputArgs {
        command: "sh".into(),
        input: "lines".into(),
        text: text.into(),
    };
    Call::new(|context| provider.write_input(context, args))
}

fn close(provider: &mut Provider) -> Call {
    let args = CloseInputArgs {
        command: "sh".into(),
        input: "lines".into(),
    };
    Call::new(|context| provider.close_input(context, args))
}

/// Polls, because neither a process nor a file that a script writes tells this one.
fn until(what: &str, mut done: impl FnMut() -> bool) {
    let end = Instant::now() + LIMIT;
    while !done() {
        assert!(Instant::now() < end, "waited too long for {what}");
        thread::sleep(Duration::from_millis(20));
    }
}

/// Whether the process runs. One that has ended and waits for its parent does not.
#[cfg(target_os = "macos")]
fn runs(id: &str) -> bool {
    let status = Command::new("/bin/ps")
        .args(["-o", "state=", "-p", id])
        .output()
        .unwrap();
    !status.stdout.is_empty() && !status.stdout.starts_with(b"Z")
}

#[cfg(target_os = "linux")]
fn runs(id: &str) -> bool {
    let row = fs::read_to_string(format!("/proc/{id}/stat")).unwrap_or_default();
    row.rsplit_once(") ")
        .is_some_and(|(_, state)| !state.starts_with('Z'))
}

/// The page's end of a stream. Its policy is that of module.contract.
struct Page(Arc<stream::Line>);

struct Output(Arc<stream::Line>);

impl stream::Output for Output {
    fn send(&self, value: Json) -> bool {
        self.0.send(value).is_some()
    }

    fn closed(&self) -> bool {
        self.0.closed()
    }

    fn on_close(&self, hook: stream::Hook) {
        self.0.on_close(hook)
    }
}

impl Drop for Output {
    fn drop(&mut self) {
        self.0.end();
    }
}

impl Page {
    fn open(provider: &mut Provider, args: RunArgs) -> Self {
        Self::start(provider, args, None).unwrap()
    }

    fn start(provider: &mut Provider, args: RunArgs, input: Option<&str>) -> Result<Self, String> {
        let line = Arc::new(stream::Line::new(64, true));
        let sender = stream::Sender::new(Arc::new(Output(line.clone())));
        let args = StartArgs {
            command: args.command,
            args: args.args,
            cwd: args.cwd,
            env: args.env,
            input: input.map(str::to_owned),
        };
        let call = Call::new(|context| provider.start(context, args, sender));
        call.answer().map(|_| Self(line))
    }

    fn line(&self) -> Option<Text> {
        self.0.next().map(|value| match value {
            Json::Line(line) => line,
            other => panic!("{other:?}"),
        })
    }

    fn next(&self) -> (String, String) {
        let (_, output, text) = self.line().expect("another line");
        (output, text)
    }

    fn rest(self) -> VecDeque<Text> {
        std::iter::from_fn(|| self.line()).collect()
    }
}

#[test]
fn a_command_answers_with_its_outputs_and_code_and_no_shell_reads_its_arguments() {
    let mut provider = Provider::default();
    let script = "echo \"$1\"; pwd; echo wrong >&2; exit 3";
    let args = asks("sh", &["-c", script, "sh", "$HOME; exit 9"], None);
    let answer = run(&mut provider, args).unwrap();
    let cwd = fs::canonicalize("/tmp").unwrap();
    assert_eq!(answer.stdout, format!("$HOME; exit 9\n{}\n", cwd.display()));
    assert_eq!((answer.code, answer.stderr.as_str()), (3., "wrong\n"));

    let answer = run(&mut provider, asks("/usr/bin/env", &[], None)).unwrap();
    assert_eq!((answer.code, answer.env.as_str()), (0., "minimal"));
    let kept = [
        "HOME=",
        "USER=",
        "LANG=",
        "TMPDIR=",
        "PATH=/usr/local/sbin:",
    ];
    for row in answer.stdout.lines() {
        assert!(kept.iter().any(|name| row.starts_with(name)), "{row}");
    }
    let killed = run(&mut provider, asks("sh", &["-c", "kill -9 $$"], None));
    assert_eq!(killed.unwrap().code, 137.);

    // A program that it leaves behind holds its output open.
    let left = run(
        &mut provider,
        asks("sh", &["-c", "sleep 60 & echo $!"], None),
    );
    let left = left.unwrap().stdout;
    assert!(runs(left.trim()));
    Command::new("kill").arg(left.trim()).status().unwrap();

    let most = ["-c", "1048576", "/dev/zero"];
    let answer = run(&mut provider, asks("head", &most, None)).unwrap();
    assert_eq!(answer.stdout.len(), 1 << 20);
    let more = ["-c", "1048577", "/dev/zero"];
    let refusal = run(&mut provider, asks("head", &more, None)).unwrap_err();
    assert!(refusal.starts_with("TooLarge"), "{refusal}");
    for (name, reason) in [
        ("no-such-tool", "was not found"),
        ("bin/sh", "a name or an absolute path"),
        ("echo one", "was not found"),
    ] {
        let refusal = run(&mut provider, asks(name, &[], None)).unwrap_err();
        assert!(refusal.contains(reason), "{refusal}");
    }
}

#[test]
fn a_line_arrives_while_the_command_goes_on_and_the_code_comes_last() {
    let dir = tempfile::tempdir().unwrap();
    let go = dir.path().join("go");
    let script = "echo one; echo; echo; i=0; until [ -e \"$1\" ]; do i=$((i+1)); [ $i -lt 400 ] || exit 9; sleep 0.05; done; echo two >&2; printf three; exit 4";
    let args = asks("sh", &["-c", script, "sh", go.to_str().unwrap()], None);
    let page = Page::open(&mut Provider::default(), args);
    assert_eq!(page.next(), ("stdout".into(), "one".into()));
    fs::write(go, "").unwrap();
    let mut rest = Vec::from(page.rest());
    // Both outputs can be ready at once.
    rest[2..4].sort_by(|a, b| a.1.cmp(&b.1));
    let rest: Vec<_> = rest.iter().map(|(_, o, text)| (&**o, &**text)).collect();
    assert_eq!(
        rest,
        [
            ("stdout", ""),
            ("stdout", ""),
            ("stderr", "two"),
            ("stdout", "three"),
            ("exit", "4"),
        ]
    );
}

#[test]
fn a_slow_command_lets_the_next_call_run() {
    let dir = tempfile::tempdir().unwrap();
    let go = dir.path().join("go");
    let script = "i=0; until [ -e \"$1\" ]; do i=$((i+1)); [ $i -lt 400 ] || exit 9; sleep 0.05; done; echo out; echo err >&2; exit 3";
    let args = asks("sh", &["-c", script, "sh", go.to_str().unwrap()], None);
    let mut provider = Provider::default();
    let slow = Call::new(|context| provider.run(context, args));
    let quick = run(&mut provider, asks("echo", &["quick"], None)).unwrap();
    assert_eq!(quick.stdout, "quick\n");
    assert!(slow.answer.try_recv().is_err());
    fs::write(go, "").unwrap();
    let slow = slow.result().unwrap();
    let said = (slow.code, &*slow.stdout, &*slow.stderr);
    assert_eq!(said, (3., "out\n", "err\n"));
}

#[test]
fn a_command_reads_what_the_page_writes_until_the_page_ends_it() {
    let script = "echo ready; while read -r line; do echo \"got $line\"; done; echo over; exit 5";
    let script = asks("sh", &["-c", script], None);
    let mut provider = Provider::default();
    let refusal = write(&mut provider, "early\n").answer().unwrap_err();
    assert!(refusal.contains("has no input \"lines\""), "{refusal}");
    let page = Page::start(&mut provider, script, Some("lines")).unwrap();
    let said = |text: &str| assert_eq!(page.next(), ("stdout".into(), text.into()));
    said("ready");
    for (text, reply) in [("one\n", "got one"), ("two\n", "got two")] {
        write(&mut provider, text).answer().unwrap();
        said(reply);
    }
    // The name belongs to this command, which still runs.
    let second = Page::start(&mut provider, asks("cat", &[], None), Some("lines"));
    assert!(second.err().unwrap().contains("another command"));
    let args = WriteInputArgs {
        command: "cat".into(),
        input: "lines".into(),
        text: "three\n".into(),
    };
    let other = Call::new(|context| provider.write_input(context, args));
    assert!(other.answer().unwrap_err().contains("`cat` has no input"));

    close(&mut provider).answer().unwrap();
    said("over");
    assert_eq!(page.next(), ("exit".into(), "5".into()));
    for late in [write(&mut provider, "late\n"), close(&mut provider)] {
        assert!(late.answer().unwrap_err().contains("has ended"));
    }
    // Without a name, a command has an empty input.
    let empty = Page::open(&mut provider, asks("cat", &[], None));
    assert_eq!(empty.next(), ("exit".into(), "0".into()));
}

#[test]
fn a_command_that_closes_its_input_refuses_further_calls_at_once() {
    let dir = tempfile::tempdir().unwrap();
    let go = dir.path().join("go");
    let script = "until [ -e \"$1\" ]; do sleep 0.05; done; exec 0<&-; exec sleep 60";
    let args = asks("sh", &["-c", script, "sh", go.to_str().unwrap()], None);
    let mut provider = Provider::default();
    let page = Page::start(&mut provider, args, Some("lines")).unwrap();
    let blocked = write(&mut provider, &"a".repeat(MUCH));
    let waiting = [write(&mut provider, "one"), close(&mut provider)];
    assert!(waiting.iter().all(|call| call.answer.try_recv().is_err()));
    fs::write(go, "").unwrap();
    let first = blocked.answer().unwrap_err();
    // Without the end that the blocked write found, this close would succeed.
    for call in waiting {
        assert_eq!(call.answer().unwrap_err(), first);
    }
    let next = write(&mut provider, "two");
    let end = close(&mut provider);
    page.0.close();
    assert!(first.contains("has ended"));
    for call in [next, end] {
        assert!(!call.deferred);
        assert_eq!(call.answer().unwrap_err(), first);
    }
}

/// More than a pipe holds.
const MUCH: usize = 1 << 20;

#[test]
fn writes_keep_their_order_when_the_command_reads_slowly() {
    let dir = tempfile::tempdir().unwrap();
    let go = dir.path().join("go");
    let script = "until [ -e \"$1\" ]; do sleep 0.05; done; tr -d a";
    let args = asks("sh", &["-c", script, "sh", go.to_str().unwrap()], None);
    let mut provider = Provider::default();
    let page = Page::start(&mut provider, args, Some("lines")).unwrap();
    let mut calls = vec![write(&mut provider, &"a".repeat(MUCH))];
    calls.extend((0..20).map(|n| write(&mut provider, &format!("{n}\n"))));
    calls.push(close(&mut provider));
    assert!(calls.iter().all(|call| call.answer.try_recv().is_err()));
    fs::write(go, "").unwrap();
    for call in calls {
        call.answer().unwrap();
    }
    let lines: Vec<_> = page.rest().into_iter().map(|line| line.2).collect();
    let mut expected: Vec<_> = (0..20).map(|n| n.to_string()).collect();
    expected.push("0".into());
    assert_eq!(lines, expected);
}

#[test]
fn a_blocked_write_ends_with_its_call_or_its_command() {
    // The command reads nothing.
    let sleeps = || asks("sh", &["-c", "echo $$; exec sleep 600"], None);
    let mut provider = Provider::default();
    let page = Page::start(&mut provider, sleeps(), Some("lines")).unwrap();
    let id = page.next().1;
    let much = "a".repeat(MUCH);
    let blocked = write(&mut provider, &much);
    let next = write(&mut provider, &much);
    // The rest of the module goes on.
    let quick = run(&mut provider, asks("echo", &["quick"], None)).unwrap();
    assert_eq!(quick.code, 0.);
    assert!(blocked.answer.try_recv().is_err());
    blocked.cancelled.store(true, Ordering::Release);
    assert!(blocked.answer().unwrap_err().contains("cancelled"));
    assert!(runs(&id) && next.answer.try_recv().is_err());

    page.0.close();
    // The next command takes the name at once. Several tries show a name that is free too late.
    for _ in 0..30 {
        let page = Page::start(&mut provider, sleeps(), Some("lines")).unwrap();
        page.0.close();
    }
    assert!(next.answer().unwrap_err().contains("has ended"));
    until("the end of the first", || !runs(&id));
}

#[test]
fn a_long_line_comes_in_parts_that_keep_their_characters() {
    let script =
        "printf a; i=0; while [ $i -lt 40000 ]; do printf 'éé'; i=$((i+1)); done; echo; echo end";
    let page = Page::open(&mut Provider::default(), asks("sh", &["-c", script], None));
    let lines = page.rest();
    let long: String = lines.iter().rev().skip(2).rev().map(|l| &*l.2).collect();
    assert_eq!(long, format!("a{}", "é".repeat(80_000)));
    assert_eq!(lines.len(), 5);
    assert_eq!(lines[3].2, "end");
}

#[test]
fn a_line_of_the_greatest_length_is_one_line() {
    let script = "line() { head -c $1 /dev/zero | tr '\\0' a; }; line 65536; echo; line 65536; printf '\\r\\n'; line 65537; echo; echo; printf end";
    let page = Page::open(&mut Provider::default(), asks("sh", &["-c", script], None));
    let lengths: Vec<_> = page.rest().iter().map(|line| line.2.len()).collect();
    assert_eq!(lengths, [65_536, 65_536, 65_536, 1, 0, 3, 1]);
}

#[cfg(target_os = "linux")]
unsafe extern "C" {
    fn signal(number: i32, handler: extern "C" fn(i32)) -> usize;
    fn siginterrupt(number: i32, flag: i32) -> i32;
    fn tgkill(process: i32, thread: i32, number: i32) -> i32;
}

#[cfg(target_os = "linux")]
#[test]
fn a_signal_to_the_app_does_not_end_the_reading() {
    use std::sync::atomic::AtomicUsize;
    const SIGNALLED: &str = "EXACT_PROCESS_SIGNALLED";
    if env::var_os(SIGNALLED).is_none() {
        let mut test = Command::new(env::current_exe().unwrap());
        test.args(["--exact", "a_signal_to_the_app_does_not_end_the_reading"]);
        let ran = test.env(SIGNALLED, "").output().unwrap();
        return assert!(ran.status.success(), "{ran:?}");
    }
    static HANDLED: AtomicUsize = AtomicUsize::new(0);
    extern "C" fn count(_: i32) {
        HANDLED.fetch_add(1, Ordering::SeqCst);
    }
    const SIGUSR1: i32 = 10;
    // SAFETY: the handler changes an atomic alone. The second call makes system calls end early.
    unsafe {
        signal(SIGUSR1, count);
        assert_eq!(siginterrupt(SIGUSR1, 1), 0);
    }
    let dir = tempfile::tempdir().unwrap();
    let go = dir.path().join("go");
    let script = "echo one; until [ -e \"$1\" ]; do sleep 0.05; done; echo two; exit 3";
    let args = ["-c", script, "sh", go.to_str().unwrap()];
    let page = Page::open(&mut Provider::default(), asks("sh", &args, None));
    assert_eq!(page.next().1, "one");

    let me = fs::read_link("/proc/thread-self").unwrap();
    let me = me.file_name().unwrap().to_str().unwrap();
    let mut others: Vec<String> = fs::read_dir("/proc/self/task")
        .unwrap()
        .map(|task| task.unwrap().file_name().into_string().unwrap())
        .collect();
    others.retain(|id| id != me);
    let sleeps = |id: &String| {
        let row = fs::read_to_string(format!("/proc/self/task/{id}/stat"));
        row.map_or(true, |row| {
            row.rsplit_once(") ").unwrap().1.starts_with('S')
        })
    };
    until("each thread to wait", || others.iter().all(sleeps));
    for id in &others {
        let process = std::process::id() as i32;
        // SAFETY: the call takes numbers alone.
        assert_eq!(unsafe { tgkill(process, id.parse().unwrap(), SIGUSR1) }, 0);
    }
    until("each handler", || {
        HANDLED.load(Ordering::SeqCst) == others.len()
    });
    // By then, a reader that took the signal for the end of the command has stopped.
    until("each thread to wait again or end", || {
        others.iter().all(sleeps)
    });
    fs::write(go, "").unwrap();
    let rest = page.rest();
    let rest: Vec<_> = rest.iter().map(|(_, o, text)| (&**o, &**text)).collect();
    assert_eq!(rest, [("stdout", "two"), ("exit", "3")]);
}

#[test]
fn a_closed_stream_and_a_cancelled_call_end_the_command_and_what_it_started() {
    // The second script ignores the request to end.
    for ignores in ["", "trap '' TERM;"] {
        let script = format!("{ignores} sleep 600 & echo $!; echo $$; wait; sleep 600");
        let mut provider = Provider::default();
        let page = Page::open(&mut provider, asks("sh", &["-c", &script], None));
        let ids = [page.next().1, page.next().1];
        assert!(ids.iter().all(|id| runs(id)));
        page.0.close();
        until("the end of both", || !ids.iter().any(|id| runs(id)));
    }

    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("ids");
    let script = "sleep 600 & echo $! $$ > \"$1.new\"; mv \"$1.new\" \"$1\"; wait";
    let args = asks("sh", &["-c", script, "sh", file.to_str().unwrap()], None);
    let call = Call::new(|context| Provider::default().run(context, args));
    until("the command", || file.exists());
    let ids = fs::read_to_string(&file).unwrap();
    assert!(ids.split_whitespace().all(runs));
    call.cancelled.store(true, Ordering::Release);
    assert!(call.result().unwrap_err().contains("cancelled"));
    until("the end of both", || !ids.split_whitespace().any(runs));
}

/// Names the file where a second process of this test says what it started.
const STARTED: &str = "EXACT_PROCESS_STARTED";

#[test]
fn the_commands_of_an_app_that_was_killed_end_too() {
    if let Some(file) = env::var_os(STARTED) {
        let mut provider = Provider::default();
        let script = "sleep 600 & echo $! $$; wait";
        let page = Page::open(&mut provider, asks("sh", &["-c", script], None));
        fs::write(file, page.next().1).unwrap();
        std::process::abort();
    }
    let dir = tempfile::tempdir().unwrap();
    let file = dir.path().join("ids");
    let mut app = Command::new(env::current_exe().unwrap());
    app.args(["--exact", "the_commands_of_an_app_that_was_killed_end_too"]);
    assert!(!app.env(STARTED, &file).output().unwrap().status.success());
    let ids = fs::read_to_string(file).unwrap();
    assert_eq!(ids.split_whitespace().count(), 2);
    until("the end of both", || !ids.split_whitespace().any(runs));
}

#[test]
fn a_command_waits_when_the_page_does_not_take_its_lines() {
    const TOTAL: usize = 100;
    let dir = tempfile::tempdir().unwrap();
    let written = dir.path().join("written");
    // Each round writes a megabyte in lines of 1000 bytes.
    let script = "line=$(printf '%0999d' 0); i=0; while [ $i -lt $2 ]; do i=$((i+1)); yes $line | head -n 1000; echo $i > \"$1\"; done";
    let count = TOTAL.to_string();
    let args = ["-c", script, "sh", written.to_str().unwrap(), &count];
    let page = Page::open(&mut Provider::default(), asks("sh", &args, None));
    let mut taken = 0;
    while let Some((_, output, text)) = page.line() {
        if output == "exit" {
            assert_eq!(text, "0");
            break;
        }
        taken += text.len() + 1;
        if taken % 100_000 == 0 {
            let written = fs::read_to_string(&written).unwrap_or_default();
            let written = written.trim().parse().unwrap_or(0) * 1_000_000;
            assert!(written <= taken + 1_000_000, "{written} of {taken}");
        }
    }
    assert_eq!(taken, TOTAL * 1_000_000);
}

fn shell(dir: &Path, name: &str, script: &str) -> std::path::PathBuf {
    let path = dir.join(name);
    fs::write(&path, format!("#!/bin/sh\n{script}\n")).unwrap();
    fs::set_permissions(&path, fs::Permissions::from_mode(0o755)).unwrap();
    path
}

/// Only this test reads or changes `SHELL`.
#[test]
fn the_login_shell_gives_its_environment_once_or_the_minimal_one_stands_in() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    let tools = root.join("tools");
    fs::create_dir(&tools).unwrap();
    shell(&tools, "my-tool", "echo \"$GREETING\"");
    let setup = format!(
        "echo asked >> {root}/asked; echo 'Welcome! A=B'; echo noise >&2\nexport PATH={root}/tools:$PATH GREETING='two\nlines'\n[ \"$1 $2 $3\" = '-l -i -c' ] || exit 1\neval \"$4\"; echo Bye",
        root = root.display()
    );
    let chatty = shell(root, "chatty", &setup);
    env::set_var("SHELL", chatty);
    let mut provider = Provider::default();
    for _ in 0..2 {
        let answer = run(&mut provider, asks("my-tool", &[], Some("login"))).unwrap();
        assert_eq!((&*answer.stdout, &*answer.env), ("two\nlines\n", "login"));
    }
    let answer = run(&mut provider, asks("env", &[], Some("login"))).unwrap();
    assert!(!answer.stdout.contains("Welcome"), "{}", answer.stdout);
    assert_eq!(fs::read_to_string(root.join("asked")).unwrap(), "asked\n");
    let refusal = run(&mut provider, asks("my-tool", &[], None)).unwrap_err();
    assert!(refusal.contains("was not found"), "{refusal}");
    let refusal = run(&mut provider, asks("sh", &[], Some("host"))).unwrap_err();
    assert!(refusal.contains("\"minimal\" or \"login\""), "{refusal}");

    let slow = if cfg!(target_os = "macos") {
        "exec sleep 60"
    } else {
        "echo Welcome"
    };
    env::set_var("SHELL", shell(root, "useless", slow));
    let began = Instant::now();
    let mut provider = Provider::default();
    let page = Page::open(&mut provider, asks("echo", &["on"], Some("login")));
    let lines = page.rest();
    let lines: Vec<_> = lines.iter().map(|(n, o, t)| (*n, &**o, &**t)).collect();
    let expected = [
        (1., "env", "minimal"),
        (2., "stdout", "on"),
        (3., "exit", "0"),
    ];
    assert_eq!(lines, expected);
    if cfg!(target_os = "macos") {
        assert!((Duration::from_secs(5)..LIMIT).contains(&began.elapsed()));
    }
}
