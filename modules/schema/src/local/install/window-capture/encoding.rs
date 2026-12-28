//! Frames awaiting encoder output and the worker that delivers them.
use std::{collections::VecDeque, sync::mpsc, thread, time::Duration};

pub(super) const LIMIT: usize = 8;

#[derive(Default)]
pub(super) struct Frames {
    pub pending: VecDeque<i64>,
    pub dropped: u64,
}

impl Frames {
    pub fn admit(&mut self, time: i64, last: Option<i64>) -> bool {
        if last.is_some_and(|last| time <= last) || self.pending.len() >= LIMIT {
            self.dropped += 1;
            return false;
        }
        true
    }

    pub fn output(&mut self, time: i64) -> Option<u64> {
        // Low-latency output is ordered. Only a known time proves that
        // the encoder skipped earlier frames. Keep this one until delivery.
        let skipped = self.pending.iter().position(|&t| t == time)?;
        self.pending.drain(..skipped);
        self.dropped += skipped as u64;
        Some(self.dropped)
    }
}

pub(super) struct Worker<E> {
    pub handle: Option<thread::JoinHandle<Result<(), E>>>,
    pub done: mpsc::Receiver<()>,
}

impl<E> Worker<E> {
    pub fn join(&mut self, failed: E) -> Result<(), E> {
        // A missing handle means consume already observed the worker exit.
        self.handle
            .take()
            .and_then(|worker| worker.join().ok())
            .unwrap_or(Err(failed))
    }

    pub fn finish(&mut self, timeout: Duration, failed: E) -> Result<(), E> {
        if self.done.recv_timeout(timeout).is_err() {
            return Err(failed);
        }
        self.join(failed)
    }
}
