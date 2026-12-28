//! How the values of a provider's stream reach the session's page (LLP 1271.008 D8).
use super::{complete, from_json, Json, Session, Shape};
use crate::answer::{Mail, Mailbox};
use exact_module_schema::StreamContract;
use exact_plan::Value;
use std::sync::{Arc, Mutex};

// `next` is for a host that has a thread for each stream.
#[allow(dead_code)]
#[path = "../../../../modules/rust-runtime/stream.rs"]
mod line;
pub(super) use line::Output as Outlet;
pub use line::Sender;

/// What a stream's senders and the page share.
pub(crate) struct Line {
    values: line::Line,
    shape: Shape,
}

impl Line {
    pub fn new(policy: StreamContract, shape: Shape) -> Self {
        let (capacity, lossless) = policy.limit();
        let values = line::Line::new(capacity, lossless);
        Self { values, shape }
    }

    /// The waiting values, and the number of the first since the stream began.
    pub fn take(&self) -> (u64, Vec<Result<Value, String>>) {
        let (first, values) = self.values.take();
        let values = values.iter().map(|value| from_json(value, &self.shape));
        (first, values.collect())
    }

    /// The page reads no more. Call it without the session's lock: a hook can drop a sender.
    pub fn close(&self) {
        self.values.close();
    }
}

/// The provider's end of a stream. The last sender dropped ends it.
pub(super) struct Output {
    pub line: Arc<Line>,
    pub mailbox: Arc<Mailbox>,
    pub session: Arc<Mutex<Session>>,
    pub key: u64,
}

impl line::Output for Output {
    fn send(&self, value: Json) -> bool {
        let first = self.line.values.send(value);
        if first == Some(true) {
            let mail = Mail::Sent(self.key, self.line.clone());
            self.mailbox.put(mail);
        }
        first.is_some()
    }

    fn closed(&self) -> bool {
        self.line.values.closed()
    }

    fn on_close(&self, hook: line::Hook) {
        self.line.values.on_close(hook)
    }
}

impl Drop for Output {
    fn drop(&mut self) {
        let last = self.line.values.end();
        let last = last.ok_or_else(|| "the stream ended without a value".into());
        complete(&self.session, self.key, last);
    }
}

#[cfg(test)]
pub(super) mod tests;
