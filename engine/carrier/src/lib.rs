//! An app's data crate as a process of its own (LLP 1172.005 E20). The session builds the
//! crate into a small executable over [`serve`] ([`built`]), starts it ([`Carrier`]), asks
//! it each call the engine releases, and delivers each answer through the engine's door.
//! The engine's thread runs no app code, and a function that panics, or a carrier that
//! dies, fails its calls and not the session.
//!
//! Both ends of the pipe are here: one line per call each way, an answer marked with
//! [`MARK`], so that what the app's own code prints is never read as an answer.
#![forbid(unsafe_code)]
#[cfg(feature = "build")]
mod build;
#[cfg(feature = "files")]
mod files;
mod host;
#[cfg(feature = "build")]
pub mod live;
mod process;
pub mod source;
mod wake;
use exact_data_seam::{DataError, DataSource, Value};
use exact_engine_api::{CallFailure, CallFailureKind, Reply};
use serde::{Deserialize, Serialize};
use std::collections::VecDeque;
use std::io::{BufRead, Write};
use std::panic::{catch_unwind, AssertUnwindSafe};

#[cfg(feature = "build")]
pub use build::{
    app_lock, app_patches, built, built_drawing, built_drawing_from, built_drawing_in,
    built_queries, construct, contents, drawing_module, environment, named_source, others_of,
    query_inputs, Generated, Inputs, Supply,
};
#[cfg(feature = "files")]
pub use files::{Files, Folders};
pub use host::{Given, Need, Nothing, SourceHost, While};
pub use process::{Carrier, Heard};
pub use wake::Waking;

#[cfg(exact_canvas_draw)]
pub fn serve_drawing(data: impl DataSource) {
    println!(
        "{}",
        serde_json::to_string(&data.canvas_surfaces()).expect("drawer roster encodes")
    );
}

/// The start of each line that carries an answer or a wake.
pub const MARK: &str = "exact-carrier ";

/// After [`MARK`], asks the session to read its live queries again.
const WAKE: &str = "\"wake\"";

/// After [`MARK`], the [`Need`] of the call that the source is answering.
const NEEDS: &str = "needs ";
/// Starts the line that carries the [`Given`] back. Calls can come before that line.
const GIVEN: &str = "given ";

/// A call as the session asks it: a key unique while the carrier runs, the source's name,
/// and its arguments as one list in the plan's value encoding.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Asked {
    pub key: u64,
    pub source: String,
    pub args: Vec<u8>,
}

/// The answer to the call asked with `key`.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct Answered {
    pub key: u64,
    pub reply: Reply,
}

/// An app's data source, answering calls by name. A carrier owns it and runs it off the
/// engine's thread; the engine never holds it, and it holds no engine.
pub struct Adapter<D>(pub D);

impl<D: DataSource> Adapter<D> {
    /// Run `source`'s function on `args` and give the reply to deliver. A function that
    /// returns an error or panics gives a failure that names the source.
    /// It gives the source no secrets.
    pub fn answer(&mut self, source: &str, args: &[u8]) -> Reply {
        self.answer_with(source, args, &mut Nothing)
    }

    /// [`Self::answer`], with a host that serves what the source needs meanwhile.
    pub fn answer_with(&mut self, source: &str, args: &[u8], host: &mut dyn SourceHost) -> Reply {
        let failed = |kind, why: &dyn std::fmt::Display| {
            let message = format!("{source}: {why}");
            Reply::Called(Err(CallFailure::new(kind, message)))
        };
        let args = match Value::from_bytes(args) {
            Ok(Value::List(args)) => args,
            _ => {
                return failed(
                    CallFailureKind::BadArguments,
                    &"the arguments are not one list value",
                )
            }
        };
        let ran = catch_unwind(AssertUnwindSafe(|| {
            host::answer(&mut self.0, source, &args, host)
        }));
        match ran {
            Ok(Ok(value)) => Reply::Called(Ok(value.to_bytes())),
            Ok(Err(error)) => failed(kind(&error), &error),
            Err(panic) => {
                let said = (panic.downcast_ref::<&str>().map(|s| s.to_string()))
                    .or_else(|| panic.downcast_ref::<String>().cloned())
                    .unwrap_or_default();
                failed(
                    CallFailureKind::Unavailable,
                    &format!("the function panicked: {said}"),
                )
            }
        }
    }
}

fn kind(error: &DataError) -> CallFailureKind {
    match error {
        DataError::UnknownSource(_) => CallFailureKind::UnknownSource,
        DataError::BadArguments(_) => CallFailureKind::BadArguments,
        _ => CallFailureKind::Unavailable,
    }
}

/// A carrier's `main`: answer each call read from standard input, in order, on standard
/// output, until the input closes.
pub fn serve<D: DataSource>(data: D) {
    // Each line is one write, so a wake from another thread cannot split an answer.
    let mut data = Waking::new(data, || {
        let _ = std::io::stdout().write_all(format!("\n{MARK}{WAKE}\n").as_bytes());
    });
    serve_lines(
        |source, args, host| data.answer_with(source, args, host),
        std::io::stdin().lock(),
        std::io::stdout(),
    );
}

/// [`serve`] over any input and output, without wakes.
pub fn serve_on<D: DataSource>(data: D, input: impl BufRead, output: impl Write) {
    let mut adapter = Adapter(data);
    serve_lines(
        |source, args, host| adapter.answer_with(source, args, host),
        input,
        output,
    );
}

/// A line that is not a call ends it, said on standard error: the session then fails what
/// it asked and starts another.
fn serve_lines(
    mut answer: impl FnMut(&str, &[u8], &mut dyn SourceHost) -> Reply,
    input: impl BufRead,
    output: impl Write,
) {
    let mut pipe = Pipe {
        input,
        output,
        waiting: VecDeque::new(),
        key: 0,
    };
    while let Some(Asked { key, source, args }) = pipe.next() {
        pipe.key = key;
        let reply = answer(&source, &args, &mut pipe);
        if !pipe.say("", &Answered { key, reply }) {
            return;
        }
    }
}

/// The carrier's end of the pipe, which also serves the needs of the call `key`.
struct Pipe<I, O> {
    input: I,
    output: O,
    /// Calls that came while a source waited for its host.
    waiting: VecDeque<Asked>,
    key: u64,
}

impl<I: BufRead, O: Write> Pipe<I, O> {
    fn next(&mut self) -> Option<Asked> {
        if let Some(asked) = self.waiting.pop_front() {
            return Some(asked);
        }
        self.read(|line| serde_json::from_str(line))
    }

    /// The next line, or nothing once the input closes or a line does not decode.
    fn read<T>(&mut self, decode: impl FnOnce(&str) -> serde_json::Result<T>) -> Option<T> {
        let mut line = String::new();
        let read = match self.input.read_line(&mut line) {
            Ok(0) => return None,
            Ok(_) => decode(&line).map_err(|e| e.to_string()),
            Err(e) => Err(e.to_string()),
        };
        read.map_err(|e| eprintln!("the carrier read a line that is not a call: {e}"))
            .ok()
    }

    /// Whether the session can still hear.
    fn say(&mut self, kind: &str, value: &impl Serialize) -> bool {
        // On a line of its own, even after something the app printed without ending a line.
        let mut line = format!("\n{MARK}{kind}").into_bytes();
        serde_json::to_writer(&mut line, value).expect("a line encodes");
        line.push(b'\n');
        self.output.write_all(&line).is_ok() && self.output.flush().is_ok()
    }
}

impl<I: BufRead, O: Write> SourceHost for Pipe<I, O> {
    fn give(&mut self, need: Need) -> Given {
        if !self.say(NEEDS, &(self.key, need)) {
            return Given::Dropped;
        }
        loop {
            let line = self.read(|line| match line.strip_prefix(GIVEN) {
                Some(given) => serde_json::from_str(given).map(Ok),
                None => serde_json::from_str(line).map(Err),
            });
            match line {
                Some(Ok(given)) => return given,
                Some(Err(asked)) => self.waiting.push_back(asked),
                None => return Given::Dropped,
            }
        }
    }
}

/// A call's arguments as JSON, as a listing shows them.
pub fn args_json(args: &[u8]) -> String {
    let mut out = String::new();
    match Value::from_bytes(args) {
        Ok(value) => exact_data_seam::encoding::untyped_json(&value, &mut out),
        Err(e) => out = format!("(not a value: {e})"),
    }
    out
}

#[cfg(exact_canvas_draw)]
mod drawing;
#[cfg(exact_canvas_draw)]
pub use drawing::{DrawCarrier, DrawWork};

#[cfg(exact_canvas_draw)]
pub use exact_data_seam::DataSource as DrawingSource;
