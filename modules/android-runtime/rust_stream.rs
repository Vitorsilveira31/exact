//! The calls from `RustStream.kt` to an app's Rust provider (LLP 1172.008.003 D3). The build
//! compiles this file into the provider's own crate if `module.contract` declares a stream.
use super::{
    module::{Context, Json},
    native::{array, write, Env, Object},
    stream::{self, Line},
};
use std::{
    ptr::null_mut,
    sync::{Arc, Weak},
};

/// Precedes the address of a line and the arguments of a stream. No encoding of a value has it.
const STREAM: u8 = 0xff;

/// Kotlin waits for the line, so its senders tell no one else.
struct Output(Arc<Line>);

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

/// The line that `next`, `close` and a call can use until `free`.
pub fn open(capacity: i32, lossless: u8) -> i64 {
    let line = Line::new(capacity as u32, lossless != 0);
    Arc::into_raw(Arc::new(line)) as i64
}

/// The lines of one provider that can still be open.
#[derive(Default)]
pub struct Lines(Vec<Weak<Line>>);

impl Lines {
    /// A call that starts a stream sends its values to the line that Kotlin opened for it.
    pub unsafe fn start<'a, 'b>(
        &mut self,
        mut context: Context<'a>,
        arguments: &'b [u8],
    ) -> (Context<'a>, &'b [u8]) {
        let stream = arguments.strip_prefix(&[STREAM]);
        let Some((line, arguments)) = stream.and_then(<[u8]>::split_first_chunk) else {
            return (context, arguments);
        };
        let line = i64::from_le_bytes(*line) as *const Line;
        let line = unsafe {
            Arc::increment_strong_count(line);
            Arc::from_raw(line)
        };
        self.0.retain(|line| line.strong_count() > 0);
        self.0.push(Arc::downgrade(&line));
        context.output = Some(Arc::new(Output(line)));
        (context, arguments)
    }

    /// The session has closed. Call it before the provider drops, because a stream forgets its
    /// hooks with its last sender, which the provider can hold.
    pub fn close(&self) {
        for line in self.0.iter().filter_map(Weak::upgrade) {
            line.close();
        }
    }
}

/// Wait for a value. It is null once the stream has ended, and empty if it has no encoding.
pub unsafe fn next(env: Env, line: i64) -> Object {
    let Some(value) = (unsafe { &*(line as *const Line) }).next() else {
        return null_mut();
    };
    let mut bytes = Vec::new();
    if write(&value, &mut bytes, &mut None).is_none() {
        bytes.clear();
    }
    unsafe { array(env, &bytes) }
}

pub unsafe fn close(line: i64) {
    unsafe { &*(line as *const Line) }.close();
}

pub unsafe fn free(line: i64) {
    drop(unsafe { Arc::from_raw(line as *const Line) });
}
